#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

#include "lighting.h"
#include "skybox.h"
#include "terrain.h"
#include "ice.h"
#include "boulder.h"
#include "drone.h"
#include "postprocess.h"

#include <cmath>
#include <iostream>
#include <iomanip>
#include <sstream>

static GLFWwindow *window;
static int windowWidth = 1024;
static int windowHeight = 768;

// Fullscreen state and saved window position and size
static bool fullscreen = false;
static int windowedX, windowedY, windowedWidth, windowedHeight;

static void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode);
static void framebuffer_size_callback(GLFWwindow *window, int width, int height);
static void toggleFullscreen();
static void cursor_callback(GLFWwindow *window, double xpos, double ypos);
static void moveDrone(float deltaTime);
static void updateCamera();

// OpenGL camera view parameters
static glm::vec3 eye_center;
static glm::vec3 lookat;
static glm::vec3 up(0.0f, 1.0f, 0.0f);
static float FoV = 45.0f;
static float zNear = 0.5f;
static float zFar = 2000.0f;

// Player, the camera follows it
static Drone drone;

// Global so it can be resized with the window
static PostProcess postProcess;

// View control
static float viewAzimuth = glm::radians(-90.0f);
static float viewPolar = glm::radians(80.0f);
static float viewDistance = 14.0f;
static float mouseSensitivity = 0.002f;
static double lastMouseX, lastMouseY;

// Ignore the jump when GLFW recentres the cursor after switching fullscreen
static bool skipMouseJump = false;

int main() {
	// Initialise GLFW
	if (!glfwInit()) {
		std::cerr << "Failed to initialize GLFW." << std::endl;
		return -1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); // For MacOS
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	// Hide window while loading
	glfwWindowHint(GLFW_VISIBLE, GL_FALSE);

	// Open a window and create its OpenGL context
	window = glfwCreateWindow(windowWidth, windowHeight, "Final Project", NULL, NULL);
	if (window == NULL) {
		std::cerr << "Failed to open a GLFW window." << std::endl;
		glfwTerminate();
		return -1;
	}
	glfwMakeContextCurrent(window);

	// Ensure we can capture the escape key being pressed below
	glfwSetInputMode(window, GLFW_STICKY_KEYS, GL_TRUE);
	glfwSetKeyCallback(window, key_callback);
	glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

	// Hide and lock mouse
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
	glfwGetCursorPos(window, &lastMouseX, &lastMouseY);
	glfwSetCursorPosCallback(window, cursor_callback);

	// Load OpenGL functions, gladLoadGL returns the loaded version, 0 on error.
	int version = gladLoadGL(glfwGetProcAddress);
	if (version == 0) {
		std::cerr << "Failed to initialize OpenGL context." << std::endl;
		return -1;
	}

	// Get window size in pixels
	glfwGetFramebufferSize(window, &windowWidth, &windowHeight);

	// HDR scene, SSAO and bloom
	postProcess.initialize(windowWidth, windowHeight);

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);

	// Skybox
	Skybox sky{};
	sky.initialize();

	// Sun, shadow maps and fog
	Lighting lighting{};
	lighting.initialize(sky.textureID);

	// Terrain
	Terrain terrain{};
	terrain.initialize();

	// Ice
	Ice ice{};
	ice.initialize();

	// Boulders
	Boulders boulders{};
	boulders.initialize(terrain.textureIDs[SNOW_TEXTURE]);

	// Drone
	drone.initialize();
	drone.position = glm::vec3(0.0f, terrainHeight(0.0f, 20.0f) + 10.0f, 20.0f);

	// Camera setup
	glm::mat4 viewMatrix, projectionMatrix;

	// Time and frame rate tracking
	static double lastTime = glfwGetTime();
	float fTime = 0.0f;			// Time for measuring fps
	unsigned long frames = 0;

	// Main loop
	do {
		double currentTime = glfwGetTime();
		float deltaTime = float(currentTime - lastTime);
		lastTime = currentTime;

		moveDrone(deltaTime);
		updateCamera();

		// Rendering
		projectionMatrix = glm::perspective(glm::radians(FoV), (float)windowWidth / windowHeight, zNear, zFar);
		viewMatrix = glm::lookAt(eye_center, lookat, up);
		glm::mat4 vp = projectionMatrix * viewMatrix;

		terrain.update(eye_center);
		boulders.update(eye_center);
		lighting.cameraPosition = eye_center;

		// Pass 1: depth from the sun, centred on the ground below the camera
		glm::vec3 ground(eye_center.x, terrainHeight(eye_center.x, eye_center.z), eye_center.z);
		for (int i = 0; i < SHADOW_CASCADES; ++i) {
			if (!lighting.beginShadowMap(i, ground))
				continue;
			terrain.renderDepth(lighting.lightMatrices[i]);
			boulders.renderDepth(lighting.lightMatrices[i]);
		}

		// Drone shadow, drawn every frame
		lighting.beginShadowMap(DRONE_SHADOW, drone.position);
		drone.renderDepth(lighting.lightMatrices[DRONE_SHADOW]);

		// Pass 2: scene from the camera, into the HDR texture
		postProcess.beginScene();

		glm::mat4 skyVP = projectionMatrix * glm::mat4(glm::mat3(viewMatrix));
		glDepthMask(GL_FALSE);
		sky.render(skyVP, lighting);
		glDepthMask(GL_TRUE);

		terrain.render(vp, lighting);
		boulders.render(vp, lighting);
		drone.render(vp, lighting);
		ice.render(vp, lighting, terrain);
		drone.renderFlames(vp);

		// Pass 3: SSAO, bloom, tone mapping and gamma onto the screen
		postProcess.render(projectionMatrix);

		// FPS tracking
		// Count number of frames over a few seconds and take average
		frames++;
		fTime += deltaTime;
		if (fTime > 2.0f) {
			float fps = frames / fTime;
			frames = 0;
			fTime = 0;

			std::stringstream stream;
			stream << std::fixed << std::setprecision(2) << "Final Project | Frames per second (FPS): " << fps;
			glfwSetWindowTitle(window, stream.str().c_str());
		}

		// Swap buffers
		glfwSwapBuffers(window);

		// Show window only when first frame is drawn
		if (!glfwGetWindowAttrib(window, GLFW_VISIBLE))
			glfwShowWindow(window);

		glfwPollEvents();

	} // Check if the ESC key was pressed or the window was closed
	while (!glfwWindowShouldClose(window));

	// Clean up
	sky.cleanup();
	terrain.cleanup();
	ice.cleanup();
	boulders.cleanup();
	drone.cleanup();
	lighting.cleanup();
	postProcess.cleanup();

	// Close OpenGL window and terminate GLFW
	glfwTerminate();

	return 0;
}

// Update sizes when window is resized
static void framebuffer_size_callback(GLFWwindow *window, int width, int height) {
	// Skip if minimised
	if (width == 0 || height == 0)
		return;

	windowWidth = width;
	windowHeight = height;
	postProcess.resize(width, height);
}

// Switch between fullscreen and windowed
static void toggleFullscreen() {
	skipMouseJump = true;

	if (!fullscreen) {
		// Save window position and size
		glfwGetWindowPos(window, &windowedX, &windowedY);
		glfwGetWindowSize(window, &windowedWidth, &windowedHeight);

		GLFWmonitor *monitor = glfwGetPrimaryMonitor();
		const GLFWvidmode *mode = glfwGetVideoMode(monitor);
		glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
	} else {
		glfwSetWindowMonitor(window, NULL, windowedX, windowedY, windowedWidth, windowedHeight, 0);
	}
	fullscreen = !fullscreen;
}

// Look around with mouse
static void cursor_callback(GLFWwindow *window, double xpos, double ypos) {
	float dx = float(xpos - lastMouseX);
	float dy = float(ypos - lastMouseY);
	lastMouseX = xpos;
	lastMouseY = ypos;

	if (skipMouseJump) {
		skipMouseJump = false;
		return;
	}

	viewAzimuth += dx * mouseSensitivity;
	viewPolar -= dy * mouseSensitivity;

	// Stop camera from flipping over
	viewPolar = glm::clamp(viewPolar, 0.05f, glm::pi<float>() - 0.05f);
}

// Move drone with keyboard
static void moveDrone(float deltaTime) {
	glm::vec3 forward(cos(viewAzimuth), 0.0f, sin(viewAzimuth));
	glm::vec3 right = glm::cross(forward, up);
	glm::vec3 direction(0.0f);

	if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) direction += forward;
	if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) direction -= forward;
	if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) direction += right;
	if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) direction -= right;
	if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) direction += up;
	if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) direction -= up;

	// Keep same speed diagonally
	if (glm::length(direction) > 0.0f)
		direction = glm::normalize(direction);

	// Boost only while moving
	bool boost = glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS && direction != glm::vec3(0.0f);

	drone.update(viewAzimuth, direction, boost, deltaTime);
}

// Follow the drone from behind
static void updateCamera() {
	// Look just above the drone so it doesn't block the view
	lookat = drone.position + up * 3.0f;

	eye_center.x = lookat.x - viewDistance * sin(viewPolar) * cos(viewAzimuth);
	eye_center.y = lookat.y + viewDistance * cos(viewPolar);
	eye_center.z = lookat.z - viewDistance * sin(viewPolar) * sin(viewAzimuth);
}

// Handle key presses
static void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode) {
	if (key == GLFW_KEY_F11 && action == GLFW_PRESS)
		toggleFullscreen();

	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
		glfwSetWindowShouldClose(window, GL_TRUE);
}

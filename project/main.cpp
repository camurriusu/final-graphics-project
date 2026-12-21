#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

#include <render/shader.h>
#include "skybox.h"
#include "terrain.h"
#include "ice.h"
#include "boulder.h"
#include "bloom.h"
#include "ssao.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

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
static void updateCamera(float deltaTime);
static glm::mat4 sunLightMatrix(const glm::vec3 &centre, float halfSize, int mapSize);

// OpenGL camera view parameters
static glm::vec3 eye_center(0.0f, 5.0f, 20.0f);
static glm::vec3 lookat;
static glm::vec3 up(0.0f, 1.0f, 0.0f);
static float FoV = 45.0f;
static float zNear = 0.5f;
static float zFar = 2000.0f;

// Sun taking direction from skybox
static glm::vec3 sunDirection(0.16f, 0.47f, 0.87f);
// Shadow mapping
// Near map is detailed, far map covers until fog is full
static constexpr int SHADOW_MAP_SIZES[SHADOW_CASCADES] = {4096, 8192};
static constexpr float SHADOW_HALF_SIZES[SHADOW_CASCADES] = {150.0f, FOG_END};
static constexpr float HILL_HEIGHT_MARGIN = 200.0f;

// Same depth range for all maps, so near maps still see casters far towards the sun
static constexpr float SHADOW_DEPTH = FOG_END + HILL_HEIGHT_MARGIN;
static GLuint depthFBOs[SHADOW_CASCADES];
static GLuint depthTextures[SHADOW_CASCADES];

// Bloom, also holds the HDR scene
static Bloom bloom;
static Ssao ssao;

static glm::vec3 sunIntensity(5.0f, 4.8f, 4.5f);

// View control
static float viewAzimuth = glm::radians(-90.0f);
static float viewPolar = glm::radians(90.0f);
static float cameraSpeed = 80.0f;
static float mouseSensitivity = 0.002f;
static double lastMouseX, lastMouseY;

// Ignore the jump when GLFW recentres the cursor after switching fullscreen
static bool skipMouseJump = false;

// Use GL_SRGB for colour images and GL_RGB for normal maps
static GLuint LoadTextureTileBox(const char *texture_file_path, const GLint format, const bool flipGreen = false) {
	int w, h, channels;
	uint8_t* img = stbi_load(texture_file_path, &w, &h, &channels, 3);

	// Convert DirectX normal map to OpenGL
	if (img && flipGreen) {
		for (int i = 0; i < w * h; ++i)
			img[i * 3 + 1] = 255 - img[i * 3 + 1];
	}

	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);

	// Repeat wrapping
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	if (img) {
		glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, img);
		glGenerateMipmap(GL_TEXTURE_2D);
	} else {
		std::cout << "Failed to load texture " << texture_file_path << std::endl;
	}
	stbi_image_free(img);

	return texture;
}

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

	// Bloom textures, also used to draw the scene in HDR
	bloom.initialize(windowWidth, windowHeight);
	ssao.initialize(windowWidth, windowHeight);

	// Create depth texture and FBO for each shadow map
	glGenTextures(SHADOW_CASCADES, depthTextures);
	glGenFramebuffers(SHADOW_CASCADES, depthFBOs);
	for (int i = 0; i < SHADOW_CASCADES; ++i) {
		glBindTexture(GL_TEXTURE_2D, depthTextures[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT16, SHADOW_MAP_SIZES[i], SHADOW_MAP_SIZES[i], 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
		const GLfloat borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
		glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
		glBindTexture(GL_TEXTURE_2D, 0);

		// Attach texture as depth buffer
		glBindFramebuffer(GL_FRAMEBUFFER, depthFBOs[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTextures[i], 0);
		glDrawBuffer(GL_NONE);
		glReadBuffer(GL_NONE);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	// Background
	glClearColor(0.5f, 0.7f, 0.9f, 0.0f);

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);

	// Skybox
	Skybox sky{};
	sky.initialize();

	// Terrain
	Terrain terrain{};
	GLuint terrainTextures[12] = {
		LoadTextureTileBox("../project/textures/T_Stock_Black_Rock_2K/T_Stock_Black_Rock_2K_BaseColor.png", GL_SRGB),
		LoadTextureTileBox("../project/textures/dark_rock_02_2k.gltf/textures/dark_rock_02_diff_2k.jpg", GL_SRGB),
		LoadTextureTileBox("../project/textures/snow_02_2k.gltf/textures/snow_02_diff_2k.jpg", GL_SRGB),
		LoadTextureTileBox("../project/textures/snow_floor_2k.gltf/textures/snow_floor_diff_2k.jpg", GL_SRGB),
		LoadTextureTileBox("../project/textures/gravel_stones_2k.gltf/textures/gravel_stones_diff_2k.jpg", GL_SRGB),
		LoadTextureTileBox("../project/textures/T_Stock_Black_Rock_2K/T_Stock_Black_Rock_2K_Normal.png", GL_RGB, true),
		LoadTextureTileBox("../project/textures/dark_rock_02_2k.gltf/textures/dark_rock_02_nor_gl_2k.jpg", GL_RGB),
		LoadTextureTileBox("../project/textures/snow_02_2k.gltf/textures/snow_02_nor_gl_2k.jpg", GL_RGB),
		LoadTextureTileBox("../project/textures/snow_floor_2k.gltf/textures/snow_floor_nor_gl_2k.jpg", GL_RGB),
		LoadTextureTileBox("../project/textures/gravel_stones_2k.gltf/textures/gravel_stones_nor_gl_2k.jpg", GL_RGB),
		LoadTextureTileBox("../project/textures/T_Stock_Black_Rock_2K/T_Stock_Black_Rock_2K_Height.png", GL_RGB),
		sky.textureID,
	};
	terrain.initialize(terrainTextures);
	eye_center.y = terrainHeight(eye_center.x, eye_center.z) + 10.0f;

	// Ice
	Ice ice{};
	GLuint iceTextures[5] = {
		LoadTextureTileBox("../project/textures/ground_0031_2k_8WrVeG/ground_0031_color_2k.jpg", GL_SRGB),
		LoadTextureTileBox("../project/textures/Snow-Capped+Ice+2K_060525/Snow-Capped Ice 2K_BaseColor.png", GL_SRGB),
		LoadTextureTileBox("../project/textures/ground_0031_2k_8WrVeG/ground_0031_normal_opengl_2k.png", GL_RGB),
		LoadTextureTileBox("../project/textures/Snow-Capped+Ice+2K_060525/Snow-Capped Ice 2K_Normal.png", GL_RGB, true),
		sky.textureID,
	};
	ice.initialize(iceTextures);

	// Boulders
	Boulders boulders{};
	boulders.initialize(terrainTextures[2], sky.textureID);

	// Camera setup
	glm::mat4 viewMatrix, projectionMatrix;

	// Time and frame rate tracking
	static double lastTime = glfwGetTime();
	float fTime = 0.0f;			// Time for measuring fps
	unsigned long frames = 0;

	// Main loop
	do {
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		double currentTime = glfwGetTime();
		float deltaTime = float(currentTime - lastTime);
		lastTime = currentTime;

		updateCamera(deltaTime);

		// Rendering
		projectionMatrix = glm::perspective(glm::radians(FoV), (float)windowWidth / windowHeight, zNear, zFar);
		viewMatrix = glm::lookAt(eye_center, lookat, up);
		glm::mat4 vp = projectionMatrix * viewMatrix;

		terrain.update(eye_center);
		boulders.update(eye_center);

		// Pass 1: depth from the sun
		// Centre shadows on ground below camera
		glm::vec3 shadowCentre(eye_center.x, terrainHeight(eye_center.x, eye_center.z), eye_center.z);
		glm::mat4 lightVPs[SHADOW_CASCADES];
		for (int i = 0; i < SHADOW_CASCADES; ++i) {
			lightVPs[i] = sunLightMatrix(shadowCentre, SHADOW_HALF_SIZES[i], SHADOW_MAP_SIZES[i]);
			glBindFramebuffer(GL_FRAMEBUFFER, depthFBOs[i]);
			glViewport(0, 0, SHADOW_MAP_SIZES[i], SHADOW_MAP_SIZES[i]);
			glClear(GL_DEPTH_BUFFER_BIT);
			terrain.renderDepth(lightVPs[i]);
			boulders.renderDepth(lightVPs[i]);
		}
		glBindFramebuffer(GL_FRAMEBUFFER, 0);

		// Pass 2: scene from the camera, into the HDR texture
		bloom.beginScene();

		glm::mat4 skyVP = projectionMatrix * glm::mat4(glm::mat3(viewMatrix));
		glDepthMask(GL_FALSE);
		sky.render(skyVP, sunDirection);
		glDepthMask(GL_TRUE);

		terrain.render(vp, sunDirection, sunIntensity, lightVPs, depthTextures, eye_center);
		boulders.render(vp, sunDirection, sunIntensity, lightVPs, depthTextures, eye_center);
		ice.render(vp, eye_center, sunDirection, sunIntensity, lightVPs, depthTextures, terrain);

		// Pass 3: ambient occlusion from the scene's depth
		ssao.render(bloom.sceneDepthTexture, projectionMatrix);

		// Pass 4: bloom, SSAO, tone mapping and gamma onto the screen
		bloom.render(ssao.textures[1]);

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
	glDeleteTextures(11, terrainTextures);	// sky deletes its own texture
	glDeleteTextures(4, iceTextures);
	glDeleteFramebuffers(SHADOW_CASCADES, depthFBOs);
	glDeleteTextures(SHADOW_CASCADES, depthTextures);
	bloom.cleanup();
	ssao.cleanup();

	// Close OpenGL window and terminate GLFW
	glfwTerminate();

	return 0;
}

// Update viewport when window is resized
static void framebuffer_size_callback(GLFWwindow *window, int width, int height) {
	// Skip if minimised
	if (width == 0 || height == 0)
		return;

	windowWidth = width;
	windowHeight = height;
	glViewport(0, 0, width, height);
	bloom.resize(width, height);
	ssao.resize(width, height);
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

// Sun's view and projection for shadow map
static glm::mat4 sunLightMatrix(const glm::vec3 &centre, const float halfSize, const int mapSize) {
	// Fixed direction so the view never rotates
	const glm::mat4 lightView = glm::lookAt(sunDirection, glm::vec3(0.0f), up);

	// Snap to texels to stop flickering
	glm::vec3 c = glm::vec3(lightView * glm::vec4(centre, 1.0f));
	const float texel = 2.0f * halfSize / mapSize;
	c.x = std::floor(c.x / texel) * texel;
	c.y = std::floor(c.y / texel) * texel;

	const glm::mat4 lightProjection = glm::ortho(
		c.x - halfSize, c.x + halfSize,
		c.y - halfSize, c.y + halfSize,
		-c.z - SHADOW_DEPTH, -c.z + SHADOW_DEPTH);
	return lightProjection * lightView;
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
	viewPolar += dy * mouseSensitivity;

	// Stop camera from flipping over
	viewPolar = glm::clamp(viewPolar, 0.05f, glm::pi<float>() - 0.05f);
}

// Move camera with keyboard
static void updateCamera(float deltaTime) {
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
		eye_center += glm::normalize(direction) * cameraSpeed * deltaTime;

	lookat.x = eye_center.x + sin(viewPolar) * cos(viewAzimuth);
	lookat.y = eye_center.y + cos(viewPolar);
	lookat.z = eye_center.z + sin(viewPolar) * sin(viewAzimuth);
}

// Handle key presses
static void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode) {
	if (key == GLFW_KEY_F11 && action == GLFW_PRESS)
		toggleFullscreen();

	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
		glfwSetWindowShouldClose(window, GL_TRUE);
}

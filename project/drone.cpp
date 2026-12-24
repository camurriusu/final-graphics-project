#include "drone.h"
#include <render/shader.h>
#include <render/texture.h>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <iostream>

// Width from claw to claw
static constexpr float DRONE_LENGTH = 6.0f;

// Leaning when flying
static const float MAX_LEAN = glm::radians(20.0f);
static constexpr float LEAN_SPEED = 5.0f;
static constexpr float LEAN_CENTRE = 2.2f;

// Mesh numbers in the model file. All flames have the same shape, in two colours
static constexpr int ROBOT_MESH = 0;
static constexpr int FLAME_MESH = 1;
static constexpr int BLUE_FLAME_MESH = 5;

void Drone::initialize() {
	tinygltf::Model file;
	if (!LoadModelFile(file, "../project/model/mech_drone/scene.gltf"))
		return;
	model.initialize(file, ROBOT_MESH);
	flame.initialize(file, FLAME_MESH);
	blueFlame.initialize(file, BLUE_FLAME_MESH);
	animation.initialize(file);
	animationTime = 0.0f;
	lean = glm::vec3(0.0f);

	programID = LoadShadersFromFile("../project/shader/drone.vert", "../project/shader/drone.frag", "../project/shader/common.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;
	mvpMatrixID = glGetUniformLocation(programID, "MVP");
	modelMatrixID = glGetUniformLocation(programID, "modelMatrix");
	jointMatricesID = glGetUniformLocation(programID, "jointMatrices");

	depthProgramID = LoadShadersFromFile("../project/shader/drone.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");
	depthJointMatricesID = glGetUniformLocation(depthProgramID, "jointMatrices");

	flameProgramID = LoadShadersFromFile("../project/shader/model.vert", "../project/shader/flame.frag");
	if (flameProgramID == 0) std::cerr << "Failed to load flame shaders." << std::endl;
	flameMvpMatrixID = glGetUniformLocation(flameProgramID, "MVP");

	// Texture units never change, so set them once
	glUseProgram(programID);
	glUniform1i(glGetUniformLocation(programID, "textureSampler"), 0);
	glUniform1i(glGetUniformLocation(programID, "normalMap"), 1);

	glUseProgram(flameProgramID);
	glUniform1i(glGetUniformLocation(flameProgramID, "textureSampler"), 0);
	glUniform1i(glGetUniformLocation(flameProgramID, "emissiveTexture"), 1);
}

// Play animation and place the drone at its position, facing away from the camera
void Drone::update(const float azimuth, const glm::vec3 &direction, const float deltaTime) {
	animationTime += deltaTime;
	animation.update(animationTime);

	// Ease towards the direction of flight, at the same speed for any frame rate
	const glm::vec3 target(direction.x, 0.0f, direction.z);
	lean = glm::mix(target, lean, std::exp(-LEAN_SPEED * deltaTime));

	modelMatrix = glm::translate(glm::mat4(1.0f), position);

	// Tilt around the middle of the body
	const float amount = glm::length(lean);
	if (amount > 0.001f) {
		const glm::vec3 centre(0.0f, LEAN_CENTRE, 0.0f);
		const glm::vec3 axis = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), lean / amount);
		modelMatrix = glm::translate(modelMatrix, centre);
		modelMatrix = glm::rotate(modelMatrix, MAX_LEAN * amount, axis);
		modelMatrix = glm::translate(modelMatrix, -centre);
	}

	// The front of the model is at -z, which is an azimuth of -90 degrees
	modelMatrix = glm::rotate(modelMatrix, -azimuth - glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	modelMatrix = glm::scale(modelMatrix, glm::vec3(DRONE_LENGTH / model.length));
}

void Drone::renderDepth(const glm::mat4 &lightMatrix) const {
	glUseProgram(depthProgramID);

	const glm::mat4 mvp = lightMatrix * modelMatrix;
	glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
	glUniformMatrix4fv(depthJointMatricesID, (GLsizei)animation.jointMatrices.size(), GL_FALSE, &animation.jointMatrices[0][0][0]);
	model.draw();
}

void Drone::render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const {
	glUseProgram(programID);

	lighting.setUniforms(programID);

	const GLuint textures[2] = {model.textureID, model.normalMapID};
	BindTextures(textures, 2);

	const glm::mat4 mvp = cameraMatrix * modelMatrix;
	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
	glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, &modelMatrix[0][0]);
	glUniformMatrix4fv(jointMatricesID, (GLsizei)animation.jointMatrices.size(), GL_FALSE, &animation.jointMatrices[0][0][0]);
	model.draw();
}

// Transparent, so draw after everything solid
void Drone::renderFlames(const glm::mat4 &cameraMatrix) const {
	glUseProgram(flameProgramID);

	// Add light on top of the scene without hiding what is behind
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);
	glDepthMask(GL_FALSE);

	for (size_t i = 0; i < animation.nodes.size(); ++i) {
		const tinygltf::Node &node = animation.nodes[i];
		if (node.mesh < FLAME_MESH)
			continue;

		const Model &cone = node.name.find("ConeBleu") == 0 ? blueFlame : flame;
		const GLuint textures[2] = {cone.textureID, cone.emissiveID};
		BindTextures(textures, 2);

		const glm::mat4 mvp = cameraMatrix * modelMatrix * animation.nodeTransforms[i];
		glUniformMatrix4fv(flameMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
		cone.draw();
	}

	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
}

void Drone::cleanup() const {
	model.cleanup();
	flame.cleanup();
	blueFlame.cleanup();
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
	glDeleteProgram(flameProgramID);
}

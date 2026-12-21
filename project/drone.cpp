#include "drone.h"
#include <render/shader.h>
#include <render/texture.h>

#include <glm/gtc/matrix_transform.hpp>

#include <iostream>

// Width from claw to claw
static constexpr float DRONE_LENGTH = 6.0f;

void Drone::initialize() {
	model.initialize("../project/model/mech_drone/scene.gltf");

	programID = LoadShadersFromFile("../project/shader/model.vert", "../project/shader/drone.frag", "../project/shader/common.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;
	mvpMatrixID = glGetUniformLocation(programID, "MVP");
	modelMatrixID = glGetUniformLocation(programID, "modelMatrix");

	depthProgramID = LoadShadersFromFile("../project/shader/depth.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");

	// Texture units never change, so set them once
	glUseProgram(programID);
	glUniform1i(glGetUniformLocation(programID, "textureSampler"), 0);
	glUniform1i(glGetUniformLocation(programID, "normalMap"), 1);
}

// Place the drone at its position, facing away from the camera
void Drone::update(const float azimuth) {
	modelMatrix = glm::translate(glm::mat4(1.0f), position);

	// The front of the model is at -z, which is an azimuth of -90 degrees
	modelMatrix = glm::rotate(modelMatrix, -azimuth - glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	modelMatrix = glm::scale(modelMatrix, glm::vec3(DRONE_LENGTH / model.length));
}

void Drone::renderDepth(const glm::mat4 &lightMatrix) const {
	glUseProgram(depthProgramID);

	const glm::mat4 mvp = lightMatrix * modelMatrix;
	glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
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
	model.draw();
}

void Drone::cleanup() const {
	model.cleanup();
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

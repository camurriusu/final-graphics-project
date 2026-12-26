#include "xwing.h"
#include "settings.h"
#include "terrain.h"
#include <render/shader.h>
#include <render/texture.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>

// Different every time the program runs
static float randomBetween(const float lowest, const float highest) {
	static std::mt19937 gen(std::random_device{}());
	return std::uniform_real_distribution<float>(lowest, highest)(gen);
}

// Seconds until the next flight
static float randomWait() {
	return randomBetween(settings.xwingMinWait, std::max(settings.xwingMinWait, settings.xwingMaxWait));
}

void XWing::initialize() {
	model.initialize("../project/model/xwing/dec_xwing.gltf");

	programID = LoadShadersFromFile("../project/shader/model.vert", "../project/shader/model.frag", "../project/shader/common.frag");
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
	glUniform1i(glGetUniformLocation(programID, "materialMap"), 2);
	SetUniform(programID, "hasSpecularColor", 0.0f);

	flying = false;
	timeLeft = randomWait();
}

// Choose a random direction, and a start hidden in the fog
void XWing::startFlight(const Drone &drone, const float azimuth) {
	const float angle = randomBetween(0.0f, 2.0f * glm::pi<float>());
	velocity = glm::vec3(sin(angle), 0.0f, cos(angle)) * settings.xwingSpeed;

	// Pass ahead of the drone where the camera looks, right above it would be off the screen
	const glm::vec3 ahead = glm::vec3(cos(azimuth), 0.0f, sin(azimuth)) * settings.xwingAhead;

	// Time to get there from the end of the fog, if the drone keeps moving like now
	const glm::vec3 droneVelocity(drone.velocity.x, 0.0f, drone.velocity.z);
	const float time = (settings.fogEnd() + settings.xwingAhead) / glm::length(velocity - droneVelocity);
	position = drone.position + ahead + (droneVelocity - velocity) * time;

	// Stay above all hills on the way
	float height = 0.0f;
	for (float t = 0.0f; t < 2.0f * time; t += 0.05f) {
		const glm::vec3 p = position + velocity * t;
		height = std::max(height, terrainHeight(p.x, p.z) + settings.xwingHillClearance);
	}
	position.y = height;

	flying = true;
	timeLeft = 2.0f * time;
}

void XWing::update(const Drone &drone, const float azimuth, const float deltaTime) {
	timeLeft -= deltaTime;

	// Use a shorter wait from the menu straight away
	if (!flying)
		timeLeft = std::min(timeLeft, std::max(settings.xwingMinWait, settings.xwingMaxWait));

	if (!flying && timeLeft < 0.0f)
		startFlight(drone, azimuth);
	if (!flying)
		return;

	position += velocity * deltaTime;

	// Disappear only once it is back in the fog
	if (timeLeft < 0.0f && glm::distance(position, drone.position) > settings.fogEnd()) {
		flying = false;
		timeLeft = randomWait();
	}

	// Nose of the model points along z
	modelMatrix = glm::translate(glm::mat4(1.0f), position);
	modelMatrix = glm::rotate(modelMatrix, std::atan2(velocity.x, velocity.z), glm::vec3(0.0f, 1.0f, 0.0f));
	modelMatrix = glm::scale(modelMatrix, glm::vec3(settings.xwingLength / model.length));
}

// Depth only, for soft shadows
void XWing::renderDepth(const glm::mat4 &cameraMatrix) const {
	if (!flying)
		return;

	glUseProgram(depthProgramID);
	const glm::mat4 mvp = cameraMatrix * modelMatrix;
	glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
	model.draw();
}

void XWing::render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const {
	if (!flying)
		return;

	glUseProgram(programID);

	const glm::mat4 mvp = cameraMatrix * modelMatrix;
	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
	glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, &modelMatrix[0][0]);
	lighting.setUniforms(programID);

	const GLuint textures[3] = {model.textureID, model.normalMapID, model.materialMapID};
	BindTextures(textures, 3);
	model.draw();
}

void XWing::cleanup() const {
	model.cleanup();
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

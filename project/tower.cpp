#include "tower.h"
#include "settings.h"
#include "terrain.h"
#include <render/shader.h>
#include <render/texture.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>

// Random places to try in each square before leaving it empty
static constexpr int PLACE_TRIES = 60;

// Squares this much wider than the distance setting give that distance on average, measured
static constexpr float SQUARE_SCALE = 1.2f;

// Part of each square that towers can be in, the rest keeps them apart
static constexpr float USED_PART = 0.7f;

// Half the width of the base for each unit of height
static constexpr float BASE_RADIUS = 0.5f;

void Towers::initialize() {
	model.initialize("../project/model/crumbling_watchtower/dec_crumbling_watchtower.gltf");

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
}

// Check ground under the base, false if it is too steep or has ice
static bool isFlat(const float x, const float z, float &lowest) {
	const float radius = settings.towerHeight * BASE_RADIUS;
	lowest = terrainHeight(x, z);
	float highest = lowest;

	// 8 points around the edge and 8 halfway
	for (int i = 0; i < 16; ++i) {
		const float angle = i * glm::pi<float>() / 4.0f;
		const float distance = i < 8 ? radius : radius / 2.0f;
		const float height = terrainHeight(x + cos(angle) * distance, z + sin(angle) * distance);
		lowest = std::min(lowest, height);
		highest = std::max(highest, height);

		if (lowest < settings.iceHeight || highest - lowest > settings.towerMaxSlope * 2.0f * radius)
			return false;
	}
	return true;
}

// Find a flat place for a tower in a square
static Tower placeTower(const int squareX, const int squareZ, const float squareSize, const Model &model) {
	// Same seed gives same tower when camera returns
	std::mt19937 gen(unsigned(squareX) * 73856093u ^ unsigned(squareZ) * 19349663u);
	std::uniform_real_distribution<float> random(0.0f, 1.0f);

	Tower tower{};
	for (int i = 0; i < PLACE_TRIES && !tower.placed; ++i) {
		const float x = (squareX + random(gen) * USED_PART) * squareSize;
		const float z = (squareZ + random(gen) * USED_PART) * squareSize;
		float ground;
		if (!isFlat(x, z, ground))
			continue;

		// On the lowest ground under it, so it never floats
		const float angle = random(gen) * 2.0f * glm::pi<float>();
		tower.placed = true;
		tower.position = glm::vec3(x, ground, z);
		tower.modelMatrix = glm::translate(glm::mat4(1.0f), tower.position);
		tower.modelMatrix = glm::rotate(tower.modelMatrix, angle, glm::vec3(0.0f, 1.0f, 0.0f));
		tower.modelMatrix = glm::scale(tower.modelMatrix, glm::vec3(settings.towerHeight / model.length));
	}
	return tower;
}

// Place towers in all squares that reach into view, and forget those outside
void Towers::update(const glm::vec3 &cameraPosition) {
	const float squareSize = settings.towerDistance * SQUARE_SCALE;
	const int cameraX = static_cast<int>(std::floor(cameraPosition.x / squareSize));
	const int cameraZ = static_cast<int>(std::floor(cameraPosition.z / squareSize));
	const int rings = static_cast<int>(settings.fogEnd() / squareSize) + 1;

	for (int z = cameraZ - rings; z <= cameraZ + rings; ++z) {
		for (int x = cameraX - rings; x <= cameraX + rings; ++x) {
			const std::pair<int, int> key(x, z);
			if (squares.count(key) == 0)
				squares[key] = placeTower(x, z, squareSize, model);
		}
	}

	for (auto it = squares.begin(); it != squares.end();) {
		if (std::abs(it->first.first - cameraX) > rings || std::abs(it->first.second - cameraZ) > rings)
			it = squares.erase(it);
		else
			++it;
	}
}

// Forget all towers, update places them again
void Towers::clear() {
	squares.clear();
}

// Opposite corners of the box around a tower
static glm::vec3 lowestCorner(const Tower &tower) {
	return tower.position - glm::vec3(settings.towerHeight * 0.6f, 0.0f, settings.towerHeight * 0.6f);
}

static glm::vec3 highestCorner(const Tower &tower) {
	return tower.position + glm::vec3(settings.towerHeight * 0.6f, settings.towerHeight, settings.towerHeight * 0.6f);
}

void Towers::renderDepth(const glm::mat4 &lightMatrix) const {
	glUseProgram(depthProgramID);

	for (const auto &square : squares) {
		const Tower &tower = square.second;
		if (!tower.placed || !isBoxVisible(lightMatrix, lowestCorner(tower), highestCorner(tower)))
			continue;

		const glm::mat4 mvp = lightMatrix * tower.modelMatrix;
		glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
		model.draw();
	}
}

void Towers::render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const {
	glUseProgram(programID);

	lighting.setUniforms(programID);
	const GLuint textures[2] = {model.textureID, model.normalMapID};
	BindTextures(textures, 2);

	for (const auto &square : squares) {
		const Tower &tower = square.second;
		if (!tower.placed || !isBoxVisible(cameraMatrix, lowestCorner(tower), highestCorner(tower)))
			continue;

		// There is no terrain to stand on behind the fog
		const glm::vec3 toTower = tower.position - lighting.cameraPosition;
		if (glm::length(glm::vec2(toTower.x, toTower.z)) > settings.fogEnd())
			continue;

		const glm::mat4 mvp = cameraMatrix * tower.modelMatrix;
		glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
		glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, &tower.modelMatrix[0][0]);
		model.draw();
	}
}

void Towers::cleanup() const {
	model.cleanup();
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

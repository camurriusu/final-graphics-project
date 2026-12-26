#include "boulder.h"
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

void Boulders::initialize(const GLuint snowTexture) {
	snowTextureID = snowTexture;

	models[0].initialize("../project/model/boulders/dec_boulder_01_2k/dec_boulder01_2k.gltf");
	models[1].initialize("../project/model/boulders/dec_namaqualand_boulder_03_2k/dec_namaqualand_boulder_03_2k.gltf");
	models[2].initialize("../project/model/boulders/dec_namaqualand_boulder_06_2k/dec_namaqualand_boulder_06_2k.gltf");
	models[3].initialize("../project/model/boulders/dec_rock_07_2k/dec_rock_07_2k.gltf");
	models[4].initialize("../project/model/boulders/dec_rock_09_2k/dec_rock_09_2k.gltf");

	programID = LoadShadersFromFile("../project/shader/model.vert", "../project/shader/boulder.frag", "../project/shader/common.frag");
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
	glUniform1i(glGetUniformLocation(programID, "snowTexture"), 2);
	glUniform1i(glGetUniformLocation(programID, "materialMap"), 3);
}

// Place groups of boulders in a chunk
static std::vector<Boulder> placeBoulders(const int chunkX, const int chunkZ, const Model models[BOULDER_MODELS]) {
	// Same seed gives same boulders when camera returns
	std::mt19937 gen(unsigned(chunkX) * 73856093u ^ unsigned(chunkZ) * 19349663u);
	std::uniform_real_distribution<float> random(0.0f, 1.0f);

	std::vector<Boulder> boulders;
	const int groups = int(random(gen) * (settings.boulderGroups + 1.0f));
	for (int i = 0; i < groups; ++i) {
		const float groupX = (chunkX + random(gen)) * CHUNK_SIZE;
		const float groupZ = (chunkZ + random(gen)) * CHUNK_SIZE;

		const int size = 1 + int(random(gen) * settings.boulderGroupSize);
		for (int j = 0; j < size; ++j) {
			const float x = groupX + (random(gen) * 2.0f - 1.0f) * settings.boulderGroupRadius;
			const float z = groupZ + (random(gen) * 2.0f - 1.0f) * settings.boulderGroupRadius;

			// Rounding can give exactly 1, so stay inside the array
			const int model = std::min(int(random(gen) * BOULDER_MODELS), BOULDER_MODELS - 1);

			// Square to make small boulders more common
			const float r = random(gen);
			const float length = settings.boulderMinLength + (settings.boulderMaxLength - settings.boulderMinLength) * r * r;
			const float angle = random(gen) * 2.0f * glm::pi<float>();

			// Lowest ground under boulder, so it never floats
			const float radius = length * 0.3f;
			const auto heights = std::minmax({
				terrainHeight(x - radius, z), terrainHeight(x + radius, z),
				terrainHeight(x, z - radius), terrainHeight(x, z + radius)});
			const float ground = heights.first;
			const float slope = (heights.second - ground) / (2.0f * radius);

			// Skip lakes and steep slopes
			if (ground < settings.iceHeight || slope > settings.boulderMaxSlope)
				continue;

			glm::mat4 modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(x, ground - length * 0.05f, z));
			modelMatrix = glm::rotate(modelMatrix, angle, glm::vec3(0.0f, 1.0f, 0.0f));
			modelMatrix = glm::scale(modelMatrix, glm::vec3(length / models[model].length));
			boulders.push_back({model, length, modelMatrix});
		}
	}
	return boulders;
}

// Place boulders up to where fog is full, in a circle, and forget those outside it
void Boulders::update(const glm::vec3 &cameraPosition) {
	const int cameraX = static_cast<int>(std::floor(cameraPosition.x / CHUNK_SIZE));
	const int cameraZ = static_cast<int>(std::floor(cameraPosition.z / CHUNK_SIZE));
	const int rings = static_cast<int>(settings.fogEnd() / CHUNK_SIZE) + 1;

	for (int z = cameraZ - rings; z <= cameraZ + rings; ++z) {
		for (int x = cameraX - rings; x <= cameraX + rings; ++x) {
			const std::pair<int, int> key(x, z);
			if (chunkDistance(x, z, cameraPosition) < settings.fogEnd() && chunks.count(key) == 0)
				chunks[key] = placeBoulders(x, z, models);
		}
	}

	for (auto it = chunks.begin(); it != chunks.end();) {
		if (chunkDistance(it->first.first, it->first.second, cameraPosition) >= settings.fogEnd())
			it = chunks.erase(it);
		else
			++it;
	}
}

// Forget all boulders, update places them again
void Boulders::clear() {
	chunks.clear();
}

// Whether a boulder is inside the view of a camera or light matrix
static bool isBoulderVisible(const glm::mat4 &matrix, const Boulder &boulder) {
	const glm::vec3 position(boulder.modelMatrix[3]);
	return isBoxVisible(matrix, position - boulder.length, position + boulder.length);
}

void Boulders::renderDepth(const glm::mat4 &lightMatrix) const {
	glUseProgram(depthProgramID);

	for (const auto &chunk : chunks) {
		for (const Boulder &boulder : chunk.second) {
			if (!isBoulderVisible(lightMatrix, boulder))
				continue;

			const Model &model = models[boulder.model];
			const glm::mat4 mvp = lightMatrix * boulder.modelMatrix;
			glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
			model.draw();
		}
	}
}

void Boulders::render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const {
	glUseProgram(programID);

	lighting.setUniforms(programID);
	SetUniform(programID, "brightness", settings.boulderBrightness);
	SetUniform(programID, "bumpStrength", settings.boulderBumps);
	SetUniform(programID, "snowBrightness", settings.snowBrightness);

	for (const auto &chunk : chunks) {
		for (const Boulder &boulder : chunk.second) {
			const glm::vec3 position(boulder.modelMatrix[3]);
			if (!isBoulderVisible(cameraMatrix, boulder) || isBoxInFog(lighting.cameraPosition, position - boulder.length, position + boulder.length))
				continue;

			const Model &model = models[boulder.model];
			const GLuint textures[4] = {model.textureID, model.normalMapID, snowTextureID, model.materialMapID};
			BindTextures(textures, 4);

			const glm::mat4 mvp = cameraMatrix * boulder.modelMatrix;
			glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
			glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, &boulder.modelMatrix[0][0]);
			model.draw();
		}
	}
}

void Boulders::cleanup() const {
	for (const Model &model : models)
		model.cleanup();
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

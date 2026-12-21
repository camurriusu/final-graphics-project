#include "boulder.h"
#include "terrain.h"
#include "ice.h"
#include <render/shader.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

// GLTF model loader
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <tiny_gltf.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>

#define BUFFER_OFFSET(i) ((char *)NULL + (i))

// Placement settings
static constexpr int MAX_GROUPS = 2;
static constexpr int MAX_GROUP_SIZE = 3;
static constexpr float GROUP_RADIUS = 15.0f;
static constexpr float MIN_LENGTH = 4.0f;
static constexpr float MAX_LENGTH = 18.0f;
static constexpr float MAX_SLOPE = 0.5f;

static GLuint LoadModelTexture(const tinygltf::Model &model, const int textureIndex, const GLint format) {
	const tinygltf::Image &image = model.images[model.textures[textureIndex].source];

	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	glTexImage2D(GL_TEXTURE_2D, 0, format, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.image.data());
	glGenerateMipmap(GL_TEXTURE_2D);

	return texture;
}

void BoulderModel::initialize(const char *filename) {
	tinygltf::Model model;
	tinygltf::TinyGLTF loader;
	std::string err;
	std::string warn;

	if (!loader.LoadASCIIFromFile(&model, &err, &warn, filename)) {
		std::cout << "Failed to load glTF: " << filename << " " << err << std::endl;
		return;
	}

	glGenVertexArrays(1, &vertexArrayID);
	glBindVertexArray(vertexArrayID);

	for (size_t i = 0; i < model.bufferViews.size(); ++i) {
		const tinygltf::BufferView &bufferView = model.bufferViews[i];
		const tinygltf::Buffer &buffer = model.buffers[bufferView.buffer];

		GLuint vbo;
		glGenBuffers(1, &vbo);
		glBindBuffer(bufferView.target, vbo);
		glBufferData(bufferView.target, bufferView.byteLength,
			&buffer.data.at(0) + bufferView.byteOffset, GL_STATIC_DRAW);
		bufferIDs[(int)i] = vbo;
	}

	// Each boulder is a single mesh with one primitive
	const tinygltf::Primitive &primitive = model.meshes[0].primitives[0];

	for (const auto &attrib : primitive.attributes) {
		int vaa = -1;
		if (attrib.first == "POSITION") vaa = 0;
		if (attrib.first == "NORMAL") vaa = 1;
		if (attrib.first == "TEXCOORD_0") vaa = 2;
		if (vaa == -1) continue;

		const tinygltf::Accessor &accessor = model.accessors[attrib.second];
		glBindBuffer(GL_ARRAY_BUFFER, bufferIDs[accessor.bufferView]);
		glEnableVertexAttribArray(vaa);
		glVertexAttribPointer(vaa, accessor.type, accessor.componentType, GL_FALSE,
			accessor.ByteStride(model.bufferViews[accessor.bufferView]), BUFFER_OFFSET(accessor.byteOffset));
	}

	const tinygltf::Accessor &indexAccessor = model.accessors[primitive.indices];
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, bufferIDs[indexAccessor.bufferView]);
	indexCount = (GLsizei)indexAccessor.count;
	indexType = indexAccessor.componentType;
	glBindVertexArray(0);

	// Find longest side
	const tinygltf::Accessor &positions = model.accessors[primitive.attributes.at("POSITION")];
	length = 0.0f;
	for (int i = 0; i < 3; ++i)
		length = std::max(length, float(positions.maxValues[i] - positions.minValues[i]));

	const tinygltf::Material &material = model.materials[primitive.material];
	textureID = LoadModelTexture(model, material.pbrMetallicRoughness.baseColorTexture.index, GL_SRGB);
	normalMapID = LoadModelTexture(model, material.normalTexture.index, GL_RGB);
}

void BoulderModel::cleanup() const {
	for (const auto &buffer : bufferIDs)
		glDeleteBuffers(1, &buffer.second);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteTextures(1, &textureID);
	glDeleteTextures(1, &normalMapID);
}

void Boulders::initialize(const GLuint snowTexture, const GLuint skyTexture) {
	snowTextureID = snowTexture;
	skyTextureID = skyTexture;

	models[0].initialize("../project/model/boulders/dec_boulder_01_2k/dec_boulder01_2k.gltf");
	models[1].initialize("../project/model/boulders/dec_namaqualand_boulder_03_2k/dec_namaqualand_boulder_03_2k.gltf");
	models[2].initialize("../project/model/boulders/dec_namaqualand_boulder_06_2k/dec_namaqualand_boulder_06_2k.gltf");
	models[3].initialize("../project/model/boulders/dec_rock_07_2k/dec_rock_07_2k.gltf");
	models[4].initialize("../project/model/boulders/dec_rock_09_2k/dec_rock_09_2k.gltf");

	programID = LoadShadersFromFile("../project/shader/boulder.vert", "../project/shader/boulder.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;

	mvpMatrixID = glGetUniformLocation(programID, "MVP");
	modelMatrixID = glGetUniformLocation(programID, "modelMatrix");
	sunDirectionID = glGetUniformLocation(programID, "sunDirection");
	sunIntensityID = glGetUniformLocation(programID, "sunIntensity");
	textureSamplerID = glGetUniformLocation(programID, "textureSampler");
	normalSamplerID = glGetUniformLocation(programID, "normalMap");
	snowSamplerID = glGetUniformLocation(programID, "snowTexture");
	skySamplerID = glGetUniformLocation(programID, "skyTexture");
	cameraPositionID = glGetUniformLocation(programID, "cameraPosition");
	fogDistanceID = glGetUniformLocation(programID, "fogDistance");
	fogFadeID = glGetUniformLocation(programID, "fogFade");
	lightMatrixID = glGetUniformLocation(programID, "lightSpaceMatrices");
	shadowMapIDs[0] = glGetUniformLocation(programID, "shadowMaps[0]");
	shadowMapIDs[1] = glGetUniformLocation(programID, "shadowMaps[1]");

	depthProgramID = LoadShadersFromFile("../project/shader/depth.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");
}

// Place groups of boulders in a chunk
static std::vector<Boulder> placeBoulders(const int chunkX, const int chunkZ, const BoulderModel models[BOULDER_MODELS]) {
	// Same seed gives same boulders when camera returns
	std::mt19937 gen(chunkX * 73856093 ^ chunkZ * 19349663);
	std::uniform_real_distribution<float> random(0.0f, 1.0f);

	std::vector<Boulder> boulders;
	const int groups = int(random(gen) * (MAX_GROUPS + 1));
	for (int i = 0; i < groups; ++i) {
		const float groupX = (chunkX + random(gen)) * CHUNK_SIZE;
		const float groupZ = (chunkZ + random(gen)) * CHUNK_SIZE;

		const int size = 1 + int(random(gen) * MAX_GROUP_SIZE);
		for (int j = 0; j < size; ++j) {
			const float x = groupX + (random(gen) * 2.0f - 1.0f) * GROUP_RADIUS;
			const float z = groupZ + (random(gen) * 2.0f - 1.0f) * GROUP_RADIUS;
			const int model = int(random(gen) * BOULDER_MODELS);

			// Square to make small boulders more common
			const float r = random(gen);
			const float length = MIN_LENGTH + (MAX_LENGTH - MIN_LENGTH) * r * r;
			const float angle = random(gen) * 2.0f * glm::pi<float>();

			// Lowest ground under boulder, so it never floats
			const float radius = length * 0.3f;
			const auto heights = std::minmax({
				terrainHeight(x - radius, z), terrainHeight(x + radius, z),
				terrainHeight(x, z - radius), terrainHeight(x, z + radius)});
			const float ground = heights.first;
			const float slope = (heights.second - ground) / (2.0f * radius);

			// Skip lakes and steep slopes
			if (ground < ICE_HEIGHT || slope > MAX_SLOPE)
				continue;

			glm::mat4 modelMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(x, ground - length * 0.05f, z));
			modelMatrix = glm::rotate(modelMatrix, angle, glm::vec3(0.0f, 1.0f, 0.0f));
			modelMatrix = glm::scale(modelMatrix, glm::vec3(length / models[model].length));
			boulders.push_back({model, modelMatrix});
		}
	}
	return boulders;
}

// Place boulders up to where fog is full, in a circle, and forget those outside it
void Boulders::update(const glm::vec3 &cameraPosition) {
	const int cameraX = static_cast<int>(std::floor(cameraPosition.x / CHUNK_SIZE));
	const int cameraZ = static_cast<int>(std::floor(cameraPosition.z / CHUNK_SIZE));
	const int rings = static_cast<int>(FOG_END / CHUNK_SIZE) + 1;

	for (int z = cameraZ - rings; z <= cameraZ + rings; ++z) {
		for (int x = cameraX - rings; x <= cameraX + rings; ++x) {
			std::pair<int, int> key(x, z);
			if (chunkDistance(x, z, cameraPosition) < FOG_END && chunks.count(key) == 0)
				chunks[key] = placeBoulders(x, z, models);
		}
	}

	for (auto it = chunks.begin(); it != chunks.end();) {
		if (chunkDistance(it->first.first, it->first.second, cameraPosition) >= FOG_END)
			it = chunks.erase(it);
		else
			++it;
	}
}

void Boulders::renderDepth(const glm::mat4 &lightMatrix) const {
	glUseProgram(depthProgramID);

	for (int i = 0; i < BOULDER_MODELS; ++i) {
		glBindVertexArray(models[i].vertexArrayID);
		for (const auto &chunk : chunks) {
			for (const Boulder &boulder : chunk.second) {
				if (boulder.model != i)
					continue;

				glm::mat4 mvp = lightMatrix * boulder.modelMatrix;
				glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
				glDrawElements(GL_TRIANGLES, models[i].indexCount, models[i].indexType, (void*)0);
			}
		}
	}
	glBindVertexArray(0);
}

void Boulders::render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 lightMatrices[SHADOW_CASCADES], const GLuint shadowMaps[SHADOW_CASCADES], const glm::vec3 &cameraPosition) const {
	glUseProgram(programID);

	glUniform3fv(sunDirectionID, 1, &sunDirection[0]);
	glUniform3fv(sunIntensityID, 1, &sunIntensity[0]);
	glUniform1i(textureSamplerID, 0);
	glUniform1i(normalSamplerID, 1);

	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, snowTextureID);
	glUniform1i(snowSamplerID, 2);

	glUniformMatrix4fv(lightMatrixID, SHADOW_CASCADES, GL_FALSE, &lightMatrices[0][0][0]);
	for (int i = 0; i < SHADOW_CASCADES; ++i) {
		glActiveTexture(GL_TEXTURE5 + i);
		glBindTexture(GL_TEXTURE_2D, shadowMaps[i]);
		glUniform1i(shadowMapIDs[i], 5 + i);
	}

	glActiveTexture(GL_TEXTURE4);
	glBindTexture(GL_TEXTURE_2D, skyTextureID);
	glUniform1i(skySamplerID, 4);
	glUniform3fv(cameraPositionID, 1, &cameraPosition[0]);
	glUniform1f(fogDistanceID, VIEW_DISTANCE);
	glUniform1f(fogFadeID, FOG_FADE);

	for (int i = 0; i < BOULDER_MODELS; ++i) {
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, models[i].textureID);
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, models[i].normalMapID);
		glBindVertexArray(models[i].vertexArrayID);

		for (const auto &chunk : chunks) {
			for (const Boulder &boulder : chunk.second) {
				if (boulder.model != i)
					continue;

				glm::mat4 mvp = cameraMatrix * boulder.modelMatrix;
				glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
				glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, &boulder.modelMatrix[0][0]);
				glDrawElements(GL_TRIANGLES, models[i].indexCount, models[i].indexType, (void*)0);
			}
		}
	}
	glBindVertexArray(0);
}

void Boulders::cleanup() const {
	for (const BoulderModel &model : models)
		model.cleanup();
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

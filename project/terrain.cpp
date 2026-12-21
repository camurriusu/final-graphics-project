#include "terrain.h"
#include "ice.h"
#include <render/shader.h>

#include <glm/gtc/noise.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

static constexpr int CHUNKS_PER_FRAME = 4;

// Hill settings
static constexpr int OCTAVES = 5;
static constexpr float HILL_WIDTH = 300.0f;
static constexpr float HILL_HEIGHT = 150.0f;

float terrainHeight(float x, float z) {
	// Layers of weaker and smaller noise
	glm::vec2 p = glm::vec2(x, z) / HILL_WIDTH;
	float height = 0.0f;
	float amplitude = 0.5f;
	for (int i = 0; i < OCTAVES; ++i) {
		height += amplitude * glm::perlin(p);
		p *= 2.0f;
		amplitude *= 0.4f;
	}

	// Square to flatten valleys
	height = glm::clamp(height + 0.5f, 0.0f, 1.0f);
	return height * height * HILL_HEIGHT;
}

void TerrainChunk::initialize(const int chunkX, const int chunkZ, const GLuint indexBufferID) {
	// Heights, with one extra point on each side for normals
	constexpr int side = CHUNK_CELLS + 3;
	std::vector<float> heights(side * side);
	for (int j = 0; j < side; ++j) {
		for (int i = 0; i < side; ++i) {
			const float x = chunkX * CHUNK_SIZE + (i - 1) * CELL_SIZE;
			const float z = chunkZ * CHUNK_SIZE + (j - 1) * CELL_SIZE;
			heights[j * side + i] = terrainHeight(x, z);
		}
	}

	hasIce = false;
	std::vector<glm::vec3> vertices;
	std::vector<glm::vec3> normals;
	for (int j = 1; j <= CHUNK_CELLS + 1; ++j) {
		for (int i = 1; i <= CHUNK_CELLS + 1; ++i) {
			float x = chunkX * CHUNK_SIZE + (i - 1) * CELL_SIZE;
			float z = chunkZ * CHUNK_SIZE + (j - 1) * CELL_SIZE;
			const float height = heights[j * side + i];
			vertices.push_back(glm::vec3(x, height, z));
			if (height < ICE_HEIGHT)
				hasIce = true;

			// Normal from slope between neighbours
			const float left = heights[j * side + i - 1];
			const float right = heights[j * side + i + 1];
			const float back = heights[(j - 1) * side + i];
			const float front = heights[(j + 1) * side + i];
			normals.push_back(glm::normalize(glm::vec3(left - right, 2.0f * CELL_SIZE, back - front)));
		}
	}

	glGenVertexArrays(1, &vertexArrayID);
	glBindVertexArray(vertexArrayID);

	glGenBuffers(1, &vertexBufferID);
	glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
	glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

	glGenBuffers(1, &normalBufferID);
	glBindBuffer(GL_ARRAY_BUFFER, normalBufferID);
	glBufferData(GL_ARRAY_BUFFER, normals.size() * sizeof(glm::vec3), normals.data(), GL_STATIC_DRAW);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
	glBindVertexArray(0);
}

void TerrainChunk::cleanup() const {
	glDeleteBuffers(1, &vertexBufferID);
	glDeleteBuffers(1, &normalBufferID);
	glDeleteVertexArrays(1, &vertexArrayID);
}

void Terrain::initialize(const GLuint textures[TERRAIN_TEXTURES]) {
	// Two triangles per cell, same for all chunks
	std::vector<GLuint> indices;
	const int row = CHUNK_CELLS + 1;
	for (int j = 0; j < CHUNK_CELLS; ++j) {
		for (int i = 0; i < CHUNK_CELLS; ++i) {
			GLuint corner = j * row + i;
			indices.insert(indices.end(), {
				corner, corner + row, corner + 1,
				corner + 1, corner + row, corner + row + 1
			});
		}
	}
	indexCount = (GLsizei)indices.size();

	glBindVertexArray(0);
	glGenBuffers(1, &indexBufferID);
	glBindBuffer(GL_ARRAY_BUFFER, indexBufferID);
	glBufferData(GL_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);

	programID = LoadShadersFromFile("../project/shader/terrain.vert", "../project/shader/terrain.frag", "../project/shader/common.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;
	mvpMatrixID = glGetUniformLocation(programID, "MVP");

	depthProgramID = LoadShadersFromFile("../project/shader/depth.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");

	// These never change, so set them once
	glUseProgram(programID);
	glUniform1f(glGetUniformLocation(programID, "iceHeight"), ICE_HEIGHT);
	const char *samplerNames[TERRAIN_TEXTURES] = {
		"rockTexture", "darkRockTexture", "snowTexture", "snowFloorTexture", "gravelTexture",
		"rockNormalMap", "darkRockNormalMap", "snowNormalMap", "snowFloorNormalMap", "gravelNormalMap",
		"rockHeightMap"
	};
	for (int i = 0; i < TERRAIN_TEXTURES; ++i) {
		glUniform1i(glGetUniformLocation(programID, samplerNames[i]), i);
		textureIDs[i] = textures[i];
	}
}

// Distance from camera to closest point of a chunk
float chunkDistance(const int chunkX, const int chunkZ, const glm::vec3 &cameraPosition) {
	const float dx = std::max({chunkX * CHUNK_SIZE - cameraPosition.x, 0.0f, cameraPosition.x - (chunkX + 1) * CHUNK_SIZE});
	const float dz = std::max({chunkZ * CHUNK_SIZE - cameraPosition.z, 0.0f, cameraPosition.z - (chunkZ + 1) * CHUNK_SIZE});
	return std::sqrt(dx * dx + dz * dz);
}

// Create chunks within load distance in a circle and delete those outside it
void Terrain::update(const glm::vec3 &cameraPosition) {
	// Use CHUNK_SIZE since we key chunks using it
	const int cameraX = static_cast<int>(std::floor(cameraPosition.x / CHUNK_SIZE));
	const int cameraZ = static_cast<int>(std::floor(cameraPosition.z / CHUNK_SIZE));

	// created tracks how many chunks we've created to avoid freezing
	int created = 0;
	const int rings = static_cast<int>(LOAD_DISTANCE / CHUNK_SIZE) + 1;
	for (int ring = 0; ring <= rings; ++ring) {
		for (int z = -ring; z <= ring; ++z) {
			for (int x = -ring; x <= ring; ++x) {
				// Skip inner rings
				if (std::abs(x) != ring && std::abs(z) != ring)
					continue;

				std::pair key(cameraX + x, cameraZ + z);
				if (created >= CHUNKS_PER_FRAME || chunks.count(key) > 0)
					continue;
				if (chunkDistance(key.first, key.second, cameraPosition) >= LOAD_DISTANCE)
					continue;

				chunks[key].initialize(key.first, key.second, indexBufferID);
				created++;
			}
		}
	}

	for (auto it = chunks.begin(); it != chunks.end();) {
		if (chunkDistance(it->first.first, it->first.second, cameraPosition) >= LOAD_DISTANCE) {
			it->second.cleanup();
			it = chunks.erase(it);
		} else {
			++it;
		}
	}
}

void Terrain::renderDepth(const glm::mat4 &lightMatrix) const {
	glUseProgram(depthProgramID);
	glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);

	for (const auto &chunk : chunks) {
		glBindVertexArray(chunk.second.vertexArrayID);
		glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, (void*)0);
	}
	glBindVertexArray(0);
}

void Terrain::render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const {
	glUseProgram(programID);

	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &cameraMatrix[0][0]);
	lighting.setUniforms(programID);

	for (int i = 0; i < TERRAIN_TEXTURES; ++i) {
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, textureIDs[i]);
	}

	for (const auto &chunk : chunks) {
		glBindVertexArray(chunk.second.vertexArrayID);
		glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, (void*)0);
	}
	glBindVertexArray(0);
}

void Terrain::cleanup() {
	for (const auto &chunk : chunks)
		chunk.second.cleanup();
	chunks.clear();
	glDeleteBuffers(1, &indexBufferID);
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

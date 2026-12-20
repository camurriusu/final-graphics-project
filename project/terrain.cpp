#include "terrain.h"
#include "ice.h"
#include <render/shader.h>

#include <glm/gtc/noise.hpp>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

static constexpr int CHUNKS_PER_FRAME = 2;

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

void TerrainChunk::initialize(int chunkX, int chunkZ, GLuint indexBufferID) {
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

	std::vector<glm::vec3> vertices;
	std::vector<glm::vec3> normals;
	for (int j = 1; j <= CHUNK_CELLS + 1; ++j) {
		for (int i = 1; i <= CHUNK_CELLS + 1; ++i) {
			float x = chunkX * CHUNK_SIZE + (i - 1) * CELL_SIZE;
			float z = chunkZ * CHUNK_SIZE + (j - 1) * CELL_SIZE;
			vertices.push_back(glm::vec3(x, heights[j * side + i], z));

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

void Terrain::initialize(const GLuint textures[11]) {
	// Two triangles per cell, shared by all chunks
	std::vector<GLuint> indices;
	constexpr int row = CHUNK_CELLS + 1;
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

	programID = LoadShadersFromFile("../project/shader/terrain.vert", "../project/shader/terrain.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;

	mvpMatrixID = glGetUniformLocation(programID, "MVP");
	sunDirectionID = glGetUniformLocation(programID, "sunDirection");
	sunIntensityID = glGetUniformLocation(programID, "sunIntensity");
	lightMatrixID = glGetUniformLocation(programID, "lightSpaceMatrix");
	shadowMapID = glGetUniformLocation(programID, "shadowMap");

	depthProgramID = LoadShadersFromFile("../project/shader/depth.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");
	iceHeightID = glGetUniformLocation(programID, "iceHeight");

	const char *samplerNames[11] = {
		"rockTexture", "darkRockTexture", "snowTexture", "snowFloorTexture", "gravelTexture",
		"rockNormalMap", "darkRockNormalMap", "snowNormalMap", "snowFloorNormalMap", "gravelNormalMap",
		"rockHeightMap"
	};
	for (int i = 0; i < 11; ++i) {
		samplerIDs[i] = glGetUniformLocation(programID, samplerNames[i]);
		textureIDs[i] = textures[i];
	}
}

// Create chunks near the camera and delete far ones
void Terrain::update(const glm::vec3 &cameraPosition) {
	// Use CHUNK_SIZE since we key chunks using it
	const int cameraX = static_cast<int>(std::floor(cameraPosition.x / CHUNK_SIZE));
	const int cameraZ = static_cast<int>(std::floor(cameraPosition.z / CHUNK_SIZE));

	// created tracks how many chunks we've created to avoid freezing
	int created = 0;
	for (int ring = 0; ring <= VIEW_CHUNKS; ++ring) {
		for (int z = -ring; z <= ring; ++z) {
			for (int x = -ring; x <= ring; ++x) {
				// Skip inner rings
				if (std::abs(x) != ring && std::abs(z) != ring)
					continue;

				std::pair key(cameraX + x, cameraZ + z);
				if (created < CHUNKS_PER_FRAME && chunks.count(key) == 0) {
					// index on world location of chunk
					chunks[key].initialize(key.first, key.second, indexBufferID);
					created++;
				}
			}
		}
	}

	for (auto it = chunks.begin(); it != chunks.end();) {
		const int distanceX = std::abs(it->first.first - cameraX);
		const int distanceZ = std::abs(it->first.second - cameraZ);
		if (distanceX > VIEW_CHUNKS + 1 || distanceZ > VIEW_CHUNKS + 1) {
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

void Terrain::render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 &lightMatrix, const GLuint shadowMap) const {
	glUseProgram(programID);

	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &cameraMatrix[0][0]);
	glUniform3fv(sunDirectionID, 1, &sunDirection[0]);
	glUniform3fv(sunIntensityID, 1, &sunIntensity[0]);
	glUniform1f(iceHeightID, ICE_HEIGHT);

	glUniformMatrix4fv(lightMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);
	glActiveTexture(GL_TEXTURE11);
	glBindTexture(GL_TEXTURE_2D, shadowMap);
	glUniform1i(shadowMapID, 11);

	for (int i = 0; i < 11; ++i) {
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, textureIDs[i]);
		glUniform1i(samplerIDs[i], i);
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

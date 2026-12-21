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

void TerrainChunk::initialize(const int chunkX, const int chunkZ, const int level, const GLuint indexBufferID) {
	detail = level;
	const int cells = DETAIL_CELLS[detail];
	const float cellSize = CHUNK_SIZE / cells;

	// Heights, with one extra point on each side for normals
	const int side = cells + 3;
	std::vector<float> heights(side * side);
	for (int j = 0; j < side; ++j) {
		for (int i = 0; i < side; ++i) {
			const float x = chunkX * CHUNK_SIZE + (i - 1) * cellSize;
			const float z = chunkZ * CHUNK_SIZE + (j - 1) * cellSize;
			heights[j * side + i] = terrainHeight(x, z);
		}
	}

	std::vector<glm::vec3> vertices;
	std::vector<glm::vec3> normals;
	for (int j = 1; j <= cells + 1; ++j) {
		for (int i = 1; i <= cells + 1; ++i) {
			float x = chunkX * CHUNK_SIZE + (i - 1) * cellSize;
			float z = chunkZ * CHUNK_SIZE + (j - 1) * cellSize;
			vertices.push_back(glm::vec3(x, heights[j * side + i], z));

			// Normal from slope between neighbours
			const float left = heights[j * side + i - 1];
			const float right = heights[j * side + i + 1];
			const float back = heights[(j - 1) * side + i];
			const float front = heights[(j + 1) * side + i];
			normals.push_back(glm::normalize(glm::vec3(left - right, 2.0f * cellSize, back - front)));
		}
	}

	// Lowest point decides whether ice is needed
	float lowest = vertices[0].y;
	for (const glm::vec3 &vertex : vertices)
		lowest = std::min(lowest, vertex.y);
	hasIce = lowest < ICE_HEIGHT;

	// Skirt: copy of each edge, lowered, in order bottom, top, left, right
	for (int edge = 0; edge < 4; ++edge) {
		for (int k = 0; k <= cells; ++k) {
			const int i = edge == 2 ? 0 : edge == 3 ? cells : k;
			const int j = edge == 0 ? 0 : edge == 1 ? cells : k;
			const int index = j * (cells + 1) + i;
			vertices.push_back(vertices[index] - glm::vec3(0.0f, SKIRT_DEPTH, 0.0f));
			normals.push_back(normals[index]);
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

void Terrain::initialize(const GLuint textures[12]) {
	// Two triangles per cell, shared by all chunks of the same detail
	glBindVertexArray(0);
	glGenBuffers(2, indexBufferIDs);
	for (int k = 0; k < 2; ++k) {
		std::vector<GLuint> indices;
		const int cells = DETAIL_CELLS[k];
		const int row = cells + 1;
		for (int j = 0; j < cells; ++j) {
			for (int i = 0; i < cells; ++i) {
				GLuint corner = j * row + i;
				indices.insert(indices.end(), {
					corner, corner + row, corner + 1,
					corner + 1, corner + row, corner + row + 1
				});
			}
		}

		// Skirt triangles on low detail only, both sides so they show from any angle
		if (k == 1) {
			const GLuint skirtStart = row * row;
			for (int edge = 0; edge < 4; ++edge) {
				for (int n = 0; n < cells; ++n) {
					const int i0 = edge == 2 ? 0 : edge == 3 ? cells : n;
					const int j0 = edge == 0 ? 0 : edge == 1 ? cells : n;
					const int i1 = edge == 2 ? 0 : edge == 3 ? cells : n + 1;
					const int j1 = edge == 0 ? 0 : edge == 1 ? cells : n + 1;
					const GLuint top0 = j0 * row + i0;
					const GLuint top1 = j1 * row + i1;
					const GLuint low0 = skirtStart + edge * row + n;
					const GLuint low1 = low0 + 1;
					indices.insert(indices.end(), {
						top0, low0, top1, top1, low0, low1,
						top0, top1, low0, top1, low1, low0
					});
				}
			}
		}

		indexCounts[k] = (GLsizei)indices.size();

		glBindBuffer(GL_ARRAY_BUFFER, indexBufferIDs[k]);
		glBufferData(GL_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);
	}

	programID = LoadShadersFromFile("../project/shader/terrain.vert", "../project/shader/terrain.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;

	mvpMatrixID = glGetUniformLocation(programID, "MVP");
	sunDirectionID = glGetUniformLocation(programID, "sunDirection");
	sunIntensityID = glGetUniformLocation(programID, "sunIntensity");
	lightMatrixID = glGetUniformLocation(programID, "lightSpaceMatrices");
	shadowMapIDs[0] = glGetUniformLocation(programID, "shadowMaps[0]");
	shadowMapIDs[1] = glGetUniformLocation(programID, "shadowMaps[1]");

	depthProgramID = LoadShadersFromFile("../project/shader/depth.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");
	iceHeightID = glGetUniformLocation(programID, "iceHeight");
	cameraPositionID = glGetUniformLocation(programID, "cameraPosition");
	fogDistanceID = glGetUniformLocation(programID, "fogDistance");
	fogFadeID = glGetUniformLocation(programID, "fogFade");

	const char *samplerNames[12] = {
		"rockTexture", "darkRockTexture", "snowTexture", "snowFloorTexture", "gravelTexture",
		"rockNormalMap", "darkRockNormalMap", "snowNormalMap", "snowFloorNormalMap", "gravelNormalMap",
		"rockHeightMap", "skyTexture"
	};
	for (int i = 0; i < 12; ++i) {
		samplerIDs[i] = glGetUniformLocation(programID, samplerNames[i]);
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
				const float distance = chunkDistance(key.first, key.second, cameraPosition);
				if (distance >= LOAD_DISTANCE || created >= CHUNKS_PER_FRAME)
					continue;

				// Low detail once the closest point is at least half in fog
				const int detail = distance < LOW_DETAIL_DISTANCE ? 0 : 1;

				// Rebuild if its level of detail changed
				auto it = chunks.find(key);
				if (it != chunks.end() && it->second.detail != detail) {
					it->second.cleanup();
					chunks.erase(it);
					it = chunks.end();
				}

				if (it == chunks.end()) {
					chunks[key].initialize(key.first, key.second, detail, indexBufferIDs[detail]);
					created++;
				}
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
		glDrawElements(GL_TRIANGLES, indexCounts[chunk.second.detail], GL_UNSIGNED_INT, (void*)0);
	}
	glBindVertexArray(0);
}

void Terrain::render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 lightMatrices[SHADOW_CASCADES], const GLuint shadowMaps[SHADOW_CASCADES], const glm::vec3 &cameraPosition) const {
	glUseProgram(programID);

	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &cameraMatrix[0][0]);
	glUniform3fv(sunDirectionID, 1, &sunDirection[0]);
	glUniform3fv(sunIntensityID, 1, &sunIntensity[0]);
	glUniform1f(iceHeightID, ICE_HEIGHT);
	glUniform3fv(cameraPositionID, 1, &cameraPosition[0]);
	glUniform1f(fogDistanceID, VIEW_DISTANCE);
	glUniform1f(fogFadeID, FOG_FADE);

	glUniformMatrix4fv(lightMatrixID, SHADOW_CASCADES, GL_FALSE, &lightMatrices[0][0][0]);
	for (int i = 0; i < SHADOW_CASCADES; ++i) {
		glActiveTexture(GL_TEXTURE12 + i);
		glBindTexture(GL_TEXTURE_2D, shadowMaps[i]);
		glUniform1i(shadowMapIDs[i], 12 + i);
	}

	for (int i = 0; i < 12; ++i) {
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, textureIDs[i]);
		glUniform1i(samplerIDs[i], i);
	}

	for (const auto &chunk : chunks) {
		glBindVertexArray(chunk.second.vertexArrayID);
		glDrawElements(GL_TRIANGLES, indexCounts[chunk.second.detail], GL_UNSIGNED_INT, (void*)0);
	}
	glBindVertexArray(0);
}

void Terrain::cleanup() {
	for (const auto &chunk : chunks)
		chunk.second.cleanup();
	chunks.clear();
	glDeleteBuffers(2, indexBufferIDs);
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

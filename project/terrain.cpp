#include "terrain.h"
#include "settings.h"
#include <render/shader.h>
#include <render/texture.h>

#include <glm/gtc/noise.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

// The sky fades into the fog colour just below the horizon, this far down for each unit of distance
static constexpr float HORIZON_MARGIN = 0.03f;

// One more ring of chunks, fully in fog, so the terrain never visibly ends
static float loadDistance() {
	return settings.fogEnd() + CHUNK_SIZE;
}

static const TextureFile TEXTURE_FILES[TERRAIN_TEXTURES] = {
	{"rockTexture", "../project/textures/T_Stock_Black_Rock_2K/T_Stock_Black_Rock_2K_BaseColor.png", GL_SRGB},
	{"darkRockTexture", "../project/textures/dark_rock_02_2k.gltf/textures/dark_rock_02_diff_2k.jpg", GL_SRGB},
	{"snowTexture", "../project/textures/snow_02_2k.gltf/textures/snow_02_diff_2k.jpg", GL_SRGB},
	{"snowFloorTexture", "../project/textures/snow_floor_2k.gltf/textures/snow_floor_diff_2k.jpg", GL_SRGB},
	{"gravelTexture", "../project/textures/gravel_stones_2k.gltf/textures/gravel_stones_diff_2k.jpg", GL_SRGB},
	{"rockNormalMap", "../project/textures/T_Stock_Black_Rock_2K/T_Stock_Black_Rock_2K_Normal.png", GL_RGB, true},
	{"darkRockNormalMap", "../project/textures/dark_rock_02_2k.gltf/textures/dark_rock_02_nor_gl_2k.jpg", GL_RGB},
	{"snowNormalMap", "../project/textures/snow_02_2k.gltf/textures/snow_02_nor_gl_2k.jpg", GL_RGB},
	{"snowFloorNormalMap", "../project/textures/snow_floor_2k.gltf/textures/snow_floor_nor_gl_2k.jpg", GL_RGB},
	{"gravelNormalMap", "../project/textures/gravel_stones_2k.gltf/textures/gravel_stones_nor_gl_2k.jpg", GL_RGB},
	{"rockHeightMap", "../project/textures/T_Stock_Black_Rock_2K/T_Stock_Black_Rock_2K_Height.png", GL_RED},
};

float terrainHeight(float x, float z) {
	// Layers of weaker and smaller noise
	glm::vec2 p = glm::vec2(x, z) / settings.hillWidth;
	float height = 0.0f;
	float amplitude = 0.5f;
	for (int i = 0; i < int(settings.octaves); ++i) {
		height += amplitude * glm::perlin(p);
		p *= settings.octaveScale;
		amplitude *= settings.octaveStrength;
	}

	// Power above 1 flattens valleys
	height = glm::clamp(height + 0.5f, 0.0f, 1.0f);
	return std::pow(height, settings.valleyFlatness) * settings.hillHeight;
}

void TerrainChunk::initialize(const int chunkX, const int chunkZ, const GLuint indexBufferID) {
	outdated = false;

	// Heights, with one extra point on each side for normals
	constexpr int side = CHUNK_CELLS + 3;
	heights.resize(side * side);
	for (int j = 0; j < side; ++j) {
		for (int i = 0; i < side; ++i) {
			const float x = chunkX * CHUNK_SIZE + (i - 1) * CELL_SIZE;
			const float z = chunkZ * CHUNK_SIZE + (j - 1) * CELL_SIZE;
			heights[j * side + i] = terrainHeight(x, z);
		}
	}

	// Starts with top and bottom swapped, then grows to fit the heights
	lowest = glm::vec3(chunkX * CHUNK_SIZE, 1e9f, chunkZ * CHUNK_SIZE);
	highest = glm::vec3(lowest.x + CHUNK_SIZE, -1e9f, lowest.z + CHUNK_SIZE);
	std::vector<glm::vec3> vertices;
	std::vector<glm::vec3> normals;
	for (int j = 1; j <= CHUNK_CELLS + 1; ++j) {
		for (int i = 1; i <= CHUNK_CELLS + 1; ++i) {
			const float x = chunkX * CHUNK_SIZE + (i - 1) * CELL_SIZE;
			const float z = chunkZ * CHUNK_SIZE + (j - 1) * CELL_SIZE;
			const float height = heights[j * side + i];
			vertices.push_back(glm::vec3(x, height, z));
			lowest.y = std::min(lowest.y, height);
			highest.y = std::max(highest.y, height);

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

void TerrainChunk::draw(const GLsizei indexCount) const {
	glBindVertexArray(vertexArrayID);
	glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, (void*)0);
	glBindVertexArray(0);
}

void TerrainChunk::cleanup() const {
	glDeleteBuffers(1, &vertexBufferID);
	glDeleteBuffers(1, &normalBufferID);
	glDeleteVertexArrays(1, &vertexArrayID);
}

void Terrain::initialize() {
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

	// Filled as an array buffer, since an element buffer needs a vertex array
	glGenBuffers(1, &indexBufferID);
	glBindBuffer(GL_ARRAY_BUFFER, indexBufferID);
	glBufferData(GL_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);

	programID = LoadShadersFromFile("../project/shader/terrain.vert", "../project/shader/terrain.frag", "../project/shader/common.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;
	mvpMatrixID = glGetUniformLocation(programID, "MVP");

	depthProgramID = LoadShadersFromFile("../project/shader/depth.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");

	LoadTextures(programID, TEXTURE_FILES, TERRAIN_TEXTURES, textureIDs);

	// Repeats, and gets its size in update
	glGenTextures(1, &heightMapID);
	glBindTexture(GL_TEXTURE_2D, heightMapID);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	heightMapChunks = 0;
	heightScale = settings.hillHeight;
	remaking = false;
}

// Distance from camera to closest point of a chunk
float chunkDistance(const int chunkX, const int chunkZ, const glm::vec3 &cameraPosition) {
	const float dx = std::max({chunkX * CHUNK_SIZE - cameraPosition.x, 0.0f, cameraPosition.x - (chunkX + 1) * CHUNK_SIZE});
	const float dz = std::max({chunkZ * CHUNK_SIZE - cameraPosition.z, 0.0f, cameraPosition.z - (chunkZ + 1) * CHUNK_SIZE});
	return std::sqrt(dx * dx + dz * dz);
}

// Whether any of a box is inside the view of a camera or light matrix
bool isBoxVisible(const glm::mat4 &matrix, const glm::vec3 &lowest, const glm::vec3 &highest) {
	const glm::mat4 rows = glm::transpose(matrix);

	// A point is inside when -w <= x <= w, same for y and z, which gives 6 planes
	for (int i = 0; i < 6; ++i) {
		const glm::vec4 plane = rows[3] + rows[i / 2] * (i % 2 == 0 ? 1.0f : -1.0f);

		// If the corner furthest inside is still outside, all of the box is
		const glm::vec3 corner(
			plane.x > 0.0f ? highest.x : lowest.x,
			plane.y > 0.0f ? highest.y : lowest.y,
			plane.z > 0.0f ? highest.z : lowest.z);
		if (glm::dot(plane, glm::vec4(corner, 1.0f)) < 0.0f)
			return false;
	}
	return true;
}

// Whether all of a box is behind full fog and below the horizon, where the sky has the same colour
bool isBoxInFog(const glm::vec3 &cameraPosition, const glm::vec3 &lowest, const glm::vec3 &highest) {
	const glm::vec3 closest = glm::clamp(cameraPosition, lowest, highest);
	return glm::distance(cameraPosition, closest) > settings.fogEnd() && highest.y < cameraPosition.y - HORIZON_MARGIN * loadDistance();
}

// Delete chunks outside the load distance and create those inside it, in a circle
void Terrain::update(const glm::vec3 &cameraPosition) {
	const int cameraX = static_cast<int>(std::floor(cameraPosition.x / CHUNK_SIZE));
	const int cameraZ = static_cast<int>(std::floor(cameraPosition.z / CHUNK_SIZE));
	const int rings = static_cast<int>(loadDistance() / CHUNK_SIZE) + 1;

	// Delete first, chunks out of range would share a place in the height map with new ones
	for (auto it = chunks.begin(); it != chunks.end();) {
		if (chunkDistance(it->first.first, it->first.second, cameraPosition) >= loadDistance()) {
			it->second.cleanup();
			it = chunks.erase(it);
		} else {
			++it;
		}
	}

	// Make the height map fit all chunks in range
	const int mapChunks = 2 * rings + 1;
	if (mapChunks != heightMapChunks) {
		heightMapChunks = mapChunks;
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, heightMapID);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_R16, mapChunks * CHUNK_CELLS, mapChunks * CHUNK_CELLS, 0, GL_RED, GL_FLOAT, NULL);
		for (const auto &chunk : chunks)
			uploadHeights(chunk.first.first, chunk.first.second, chunk.second);
	}

	// Make all missing chunks, but only a few outdated ones, closest rings first
	const int maxRemakes = int(settings.chunkRemakes);
	int remade = 0;
	for (int ring = 0; ring <= rings; ++ring) {
		for (int z = -ring; z <= ring; ++z) {
			for (int x = -ring; x <= ring; ++x) {
				if (std::max(std::abs(x), std::abs(z)) != ring)
					continue;

				const std::pair<int, int> key(cameraX + x, cameraZ + z);
				if (chunkDistance(key.first, key.second, cameraPosition) >= loadDistance())
					continue;

				if (chunks.count(key) == 1) {
					if (!chunks[key].outdated || remade == maxRemakes)
						continue;
					chunks[key].cleanup();
					++remade;
				}
				chunks[key].initialize(key.first, key.second, indexBufferID);
				uploadHeights(key.first, key.second, chunks[key]);
			}
		}
	}

	// No outdated chunks left
	if (remaking && remade < maxRemakes) {
		remaking = false;
		setHeightScale(settings.hillHeight);
	}
}

// Make all chunks again after a setting changed, the old ones stay until update replaces them
void Terrain::remake() {
	for (auto &chunk : chunks)
		chunk.second.outdated = true;
	remaking = true;

	// Old and new hills both have to fit in the height map
	if (std::abs(settings.hillHeight) > std::abs(heightScale))
		setHeightScale(settings.hillHeight);
}

void Terrain::setHeightScale(const float scale) {
	if (scale == heightScale)
		return;
	heightScale = scale;
	for (const auto &chunk : chunks)
		uploadHeights(chunk.first.first, chunk.first.second, chunk.second);
}

// Copy heights of a chunk into its place in the height map, which repeats
void Terrain::uploadHeights(const int chunkX, const int chunkZ, const TerrainChunk &chunk) const {
	std::vector<float> scaled;
	for (int j = 1; j <= CHUNK_CELLS; ++j) {
		for (int i = 1; i <= CHUNK_CELLS; ++i)
			scaled.push_back(heightScale == 0.0f ? 0.0f : chunk.heights[j * (CHUNK_CELLS + 3) + i] / heightScale);
	}

	// % gives negative results for negative numbers
	const int x = (chunkX % heightMapChunks + heightMapChunks) % heightMapChunks;
	const int z = (chunkZ % heightMapChunks + heightMapChunks) % heightMapChunks;
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, heightMapID);
	glTexSubImage2D(GL_TEXTURE_2D, 0, x * CHUNK_CELLS, z * CHUNK_CELLS, CHUNK_CELLS, CHUNK_CELLS, GL_RED, GL_FLOAT, scaled.data());
}

// Delete all chunks
void Terrain::clear() {
	for (const auto &chunk : chunks)
		chunk.second.cleanup();
	chunks.clear();
}

void Terrain::renderDepth(const glm::mat4 &lightMatrix) const {
	glUseProgram(depthProgramID);
	glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);

	for (const auto &chunk : chunks) {
		if (isBoxVisible(lightMatrix, chunk.second.lowest, chunk.second.highest))
			chunk.second.draw(indexCount);
	}
}

// Also used for reflections of the terrain, program must be in use
void Terrain::setMaterialUniforms(const GLuint programID) const {
	SetUniform(programID, "iceHeight", settings.iceHeight);
	SetUniform(programID, "rockSteepness", settings.rockSteepness);
	SetUniform(programID, "rockEdgeWidth", settings.rockEdgeWidth);
	SetUniform(programID, "edgeRoughness", settings.rockEdgeRoughness);
	SetUniform(programID, "tileSize", settings.terrainTileSize);
	SetUniform(programID, "bumpStrength", settings.terrainBumps);
	SetUniform(programID, "rockBrightness", settings.rockBrightness);
	SetUniform(programID, "snowBrightness", settings.snowBrightness);
	SetUniform(programID, "gravelBrightness", settings.gravelBrightness);
	SetUniform(programID, "rockPatchSize", settings.rockPatchSize);
	SetUniform(programID, "snowPatchSize", settings.snowPatchSize);
	SetUniform(programID, "shoreHeight", settings.shoreHeight);
}

void Terrain::render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const {
	glUseProgram(programID);

	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &cameraMatrix[0][0]);
	lighting.setUniforms(programID);
	BindTextures(textureIDs, TERRAIN_TEXTURES);
	setMaterialUniforms(programID);

	for (const auto &chunk : chunks) {
		const glm::vec3 &lowest = chunk.second.lowest;
		const glm::vec3 &highest = chunk.second.highest;
		if (isBoxVisible(cameraMatrix, lowest, highest) && !isBoxInFog(lighting.cameraPosition, lowest, highest))
			chunk.second.draw(indexCount);
	}
}

void Terrain::cleanup() {
	clear();
	glDeleteBuffers(1, &indexBufferID);
	glDeleteTextures(TERRAIN_TEXTURES, textureIDs);
	glDeleteTextures(1, &heightMapID);
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

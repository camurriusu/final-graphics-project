#ifndef TERRAIN_H
#define TERRAIN_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <map>
#include <utility>
#include <vector>

#include "lighting.h"

// Chunk settings
constexpr int CHUNK_CELLS = 50;
constexpr float CELL_SIZE = 2.0f;
constexpr float CHUNK_SIZE = CHUNK_CELLS * CELL_SIZE;

// Outdated chunks made again each frame, more is faster but makes frames slower
constexpr int REMAKES_PER_FRAME = 4;

constexpr int TERRAIN_TEXTURES = 11;

// Position in textureIDs, also used on boulders
constexpr int SNOW_TEXTURE = 2;

// Height image of the rock, also used in reflections
constexpr int ROCK_HEIGHT_TEXTURE = 10;

float terrainHeight(float x, float z);
float chunkDistance(int chunkX, int chunkZ, const glm::vec3 &cameraPosition);
bool isBoxVisible(const glm::mat4 &matrix, const glm::vec3 &lowest, const glm::vec3 &highest);
bool isBoxInFog(const glm::vec3 &cameraPosition, const glm::vec3 &lowest, const glm::vec3 &highest);

struct TerrainChunk {
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint normalBufferID;

	// Opposite corners of the box around the chunk
	glm::vec3 lowest;
	glm::vec3 highest;

	// For ray tracing
	std::vector<float> heights;

	// Made with old settings
	bool outdated;

	void initialize(int chunkX, int chunkZ, GLuint indexBufferID);
	void draw(GLsizei indexCount) const;
	void cleanup() const;
};

struct Terrain {
	std::map<std::pair<int, int>, TerrainChunk> chunks;

	// Shared by all chunks
	GLuint indexBufferID;
	GLsizei indexCount;

	GLuint textureIDs[TERRAIN_TEXTURES];

	// Heights of all chunks for ray tracing, from 0 to 1 times the scale
	GLuint heightMapID;
	int heightMapChunks;
	float heightScale;

	// Some chunks are still outdated
	bool remaking;

	GLuint mvpMatrixID;
	GLuint programID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize();
	void update(const glm::vec3 &cameraPosition);
	void remake();
	void clear();
	void setHeightScale(float scale);
	void uploadHeights(int chunkX, int chunkZ, const TerrainChunk &chunk) const;
	void setMaterialUniforms(GLuint programID) const;
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const;
	void cleanup();
};

#endif //TERRAIN_H

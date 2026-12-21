#ifndef TERRAIN_H
#define TERRAIN_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <map>
#include <utility>

#include "lighting.h"

// Chunk settings
constexpr int CHUNK_CELLS = 50;
constexpr float CELL_SIZE = 2.0f;
constexpr float CHUNK_SIZE = CHUNK_CELLS * CELL_SIZE;

// No fog until view distance, then fog fades in until fog end
constexpr int VIEW_CHUNKS = 8;
constexpr float VIEW_DISTANCE = VIEW_CHUNKS * CHUNK_SIZE;
constexpr float FOG_FADE = 200.0f;
constexpr float FOG_END = VIEW_DISTANCE + FOG_FADE;

// One more ring of chunks, fully in fog, so the terrain never visibly ends
constexpr float LOAD_DISTANCE = FOG_END + CHUNK_SIZE;

constexpr int TERRAIN_TEXTURES = 11;

float terrainHeight(float x, float z);
float chunkDistance(int chunkX, int chunkZ, const glm::vec3 &cameraPosition);

struct TerrainChunk {
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint normalBufferID;

	// Whether any ground is below the ice
	bool hasIce;

	void initialize(int chunkX, int chunkZ, GLuint indexBufferID);
	void cleanup() const;
};

struct Terrain {
	std::map<std::pair<int, int>, TerrainChunk> chunks;

	// Shared by all chunks
	GLuint indexBufferID;
	GLsizei indexCount;

	GLuint textureIDs[TERRAIN_TEXTURES];

	GLuint mvpMatrixID;
	GLuint programID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize(const GLuint textures[TERRAIN_TEXTURES]);
	void update(const glm::vec3 &cameraPosition);
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const;
	void cleanup();
};

#endif //TERRAIN_H

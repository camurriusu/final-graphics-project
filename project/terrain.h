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
constexpr float VIEW_DISTANCE = 800.0f;
constexpr float FOG_FADE = 200.0f;
constexpr float FOG_END = VIEW_DISTANCE + FOG_FADE;

// One more ring of chunks, fully in fog, so the terrain never visibly ends
constexpr float LOAD_DISTANCE = FOG_END + CHUNK_SIZE;

// Ground below this is under a frozen lake
constexpr float ICE_HEIGHT = 10.0f;

constexpr int TERRAIN_TEXTURES = 11;

// Position in textureIDs, also used on boulders
constexpr int SNOW_TEXTURE = 2;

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

	GLuint mvpMatrixID;
	GLuint programID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize();
	void update(const glm::vec3 &cameraPosition);
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const;
	void cleanup();
};

#endif //TERRAIN_H

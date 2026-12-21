#ifndef TERRAIN_H
#define TERRAIN_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <map>
#include <utility>

// Chunk settings
constexpr int CHUNK_CELLS = 50;
constexpr float CELL_SIZE = 2.0f;
constexpr float CHUNK_SIZE = CHUNK_CELLS * CELL_SIZE;
// Cells per chunk for each level of detail: full, then low for chunks at least half in fog
constexpr int DETAIL_CELLS[2] = {50, 10};

// Strip hanging down from low detail chunk edges, hiding gaps next to full detail chunks
constexpr float SKIRT_DEPTH = 10.0f;

// No fog until view distance, then fog fades in until fog end
constexpr int VIEW_CHUNKS = 8;
constexpr float VIEW_DISTANCE = VIEW_CHUNKS * CHUNK_SIZE;
constexpr float FOG_FADE = 200.0f;
constexpr float FOG_END = VIEW_DISTANCE + FOG_FADE;

// Low detail from one chunk beyond where fog is 50%
constexpr float LOW_DETAIL_DISTANCE = VIEW_DISTANCE + FOG_FADE * 0.5f + CHUNK_SIZE;

// One more ring of chunks, fully in fog, so the terrain never visibly ends
constexpr float LOAD_DISTANCE = FOG_END + CHUNK_SIZE;

// Shadow maps: a detailed one near the camera and a coarse one for the distance
constexpr int SHADOW_CASCADES = 2;

float terrainHeight(float x, float z);
float chunkDistance(int chunkX, int chunkZ, const glm::vec3 &cameraPosition);

struct TerrainChunk {
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint normalBufferID;

	// Level of detail: 0 full, 1 low
	int detail;

	// Whether any ground is below the ice
	bool hasIce;

	void initialize(int chunkX, int chunkZ, int detail, GLuint indexBufferID);
	void cleanup() const;
};

struct Terrain {
	std::map<std::pair<int, int>, TerrainChunk> chunks;

	// One for each level of detail
	GLuint indexBufferIDs[2];
	GLsizei indexCounts[2];

	GLuint textureIDs[12];

	GLuint mvpMatrixID;
	GLuint sunDirectionID;
	GLuint sunIntensityID;
	GLuint iceHeightID;
	GLuint cameraPositionID;
	GLuint fogDistanceID;
	GLuint fogFadeID;
	GLuint samplerIDs[12];
	GLuint programID;
	GLuint lightMatrixID;
	GLuint shadowMapIDs[SHADOW_CASCADES];

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize(const GLuint textures[12]);
	void update(const glm::vec3 &cameraPosition);
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 lightMatrices[SHADOW_CASCADES], const GLuint shadowMaps[SHADOW_CASCADES], const glm::vec3 &cameraPosition) const;
	void cleanup();
};

#endif //TERRAIN_H

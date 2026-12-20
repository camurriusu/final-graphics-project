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
constexpr int VIEW_CHUNKS = 5;

float terrainHeight(float x, float z);

struct TerrainChunk {
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint normalBufferID;

	void initialize(int chunkX, int chunkZ, GLuint indexBufferID);
	void cleanup() const;
};

struct Terrain {
	std::map<std::pair<int, int>, TerrainChunk> chunks;

	GLuint indexBufferID;
	GLsizei indexCount;

	GLuint textureIDs[11];

	GLuint mvpMatrixID;
	GLuint sunDirectionID;
	GLuint sunIntensityID;
	GLuint iceHeightID;
	GLuint samplerIDs[11];
	GLuint programID;
	GLuint lightMatrixID;
	GLuint shadowMapID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize(const GLuint textures[11]);
	void update(const glm::vec3 &cameraPosition);
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 &lightMatrix, GLuint shadowMap) const;
	void cleanup();
};

#endif //TERRAIN_H

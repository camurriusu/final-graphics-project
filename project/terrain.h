#ifndef TERRAIN_H
#define TERRAIN_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <map>
#include <utility>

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

	// Rock, snow and snow floor, then their normal maps, then rock height
	GLuint textureIDs[7];

	GLuint mvpMatrixID;
	GLuint sunDirectionID;
	GLuint sunIntensityID;
	GLuint samplerIDs[7];
	GLuint programID;

	void initialize(const GLuint textures[7]);
	void update(const glm::vec3 &cameraPosition);
	void render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity) const;
	void cleanup();
};

#endif //TERRAIN_H

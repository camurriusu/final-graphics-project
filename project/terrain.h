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

	GLuint rockTextureID;
	GLuint snowTextureID;
	GLuint snowFloorTextureID;

	GLuint mvpMatrixID;
	GLuint sunDirectionID;
	GLuint sunIntensityID;
	GLuint rockSamplerID;
	GLuint snowSamplerID;
	GLuint snowFloorSamplerID;
	GLuint programID;

	void initialize(GLuint rockTexture, GLuint snowTexture, GLuint snowFloorTexture);
	void update(const glm::vec3 &cameraPosition);
	void render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity) const;
	void cleanup();
};

#endif //TERRAIN_H

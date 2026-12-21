#ifndef BOULDER_H
#define BOULDER_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <map>
#include <utility>
#include <vector>

#include "terrain.h"

constexpr int BOULDER_MODELS = 5;

struct BoulderModel {
	GLuint vertexArrayID;
	std::map<int, GLuint> bufferIDs;
	GLuint textureID;
	GLuint normalMapID;

	GLsizei indexCount;
	GLenum indexType;

	// Longest side, used for scaling
	float length;

	void initialize(const char *filename);
	void cleanup() const;
};

struct Boulder {
	int model;
	glm::mat4 modelMatrix;
};

struct Boulders {
	BoulderModel models[BOULDER_MODELS];

	// Boulders in each chunk near camera
	std::map<std::pair<int, int>, std::vector<Boulder>> chunks;

	GLuint mvpMatrixID;
	GLuint modelMatrixID;
	GLuint sunDirectionID;
	GLuint sunIntensityID;
	GLuint textureSamplerID;
	GLuint normalSamplerID;
	GLuint snowSamplerID;
	GLuint snowTextureID;
	GLuint skySamplerID;
	GLuint skyTextureID;
	GLuint cameraPositionID;
	GLuint fogDistanceID;
	GLuint fogFadeID;
	GLuint programID;
	GLuint lightMatrixID;
	GLuint shadowMapIDs[SHADOW_CASCADES];

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize(GLuint snowTexture, GLuint skyTexture);
	void update(const glm::vec3 &cameraPosition);
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 lightMatrices[SHADOW_CASCADES], const GLuint shadowMaps[SHADOW_CASCADES], const glm::vec3 &cameraPosition) const;
	void cleanup() const;
};

#endif //BOULDER_H

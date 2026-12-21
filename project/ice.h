#ifndef ICE_H
#define ICE_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include "terrain.h"

constexpr float ICE_HEIGHT = 10.0f;

struct Ice {
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint indexBufferID;

	// Colour, normal map and sky
	GLuint textureIDs[5];

	GLuint mvpMatrixID;
	GLuint modelOffsetID;
	GLuint cameraPositionID;
	GLuint sunDirectionID;
	GLuint sunIntensityID;
	GLuint samplerIDs[5];
	GLuint programID;
	GLuint lightMatrixID;
	GLuint shadowMapIDs[SHADOW_CASCADES];
	GLuint fogDistanceID;
	GLuint fogFadeID;

	void initialize(const GLuint textures[5]);
	void render(const glm::mat4 &cameraMatrix, const glm::vec3 &cameraPosition, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 lightMatrices[SHADOW_CASCADES], const GLuint shadowMaps[SHADOW_CASCADES], const Terrain &terrain) const;
	void cleanup() const;
};

#endif //ICE_H

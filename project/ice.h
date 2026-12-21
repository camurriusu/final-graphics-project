#ifndef ICE_H
#define ICE_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include "lighting.h"
#include "terrain.h"

constexpr float ICE_HEIGHT = 10.0f;
constexpr int ICE_TEXTURES = 4;

struct Ice {
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint indexBufferID;

	// Colours and normal maps
	GLuint textureIDs[ICE_TEXTURES];

	GLuint mvpMatrixID;
	GLuint modelOffsetID;
	GLuint programID;

	void initialize(const GLuint textures[ICE_TEXTURES]);
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting, const Terrain &terrain) const;
	void cleanup() const;
};

#endif //ICE_H

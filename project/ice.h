#ifndef ICE_H
#define ICE_H

#include <glad/gl.h>
#include <glm/glm.hpp>

constexpr float ICE_HEIGHT = 10.0f;

struct Ice {
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint indexBufferID;

	// Colour, normal map and sky
	GLuint textureIDs[3];

	GLuint mvpMatrixID;
	GLuint modelOffsetID;
	GLuint cameraPositionID;
	GLuint sunDirectionID;
	GLuint sunIntensityID;
	GLuint samplerIDs[3];
	GLuint programID;

	void initialize(const GLuint textures[3]);
	void render(const glm::mat4 &cameraMatrix, const glm::vec3 &cameraPosition, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity) const;
	void cleanup() const;
};

#endif //ICE_H

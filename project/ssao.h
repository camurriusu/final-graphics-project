#ifndef SSAO_H
#define SSAO_H

#include <glad/gl.h>
#include <glm/glm.hpp>

struct Ssao {
	// Occlusion, then blurred, at half size
	GLuint FBOs[2];
	GLuint textures[2];

	int width;
	int height;

	GLuint vertexArrayID;

	GLuint ssaoProgramID;
	GLuint blurProgramID;
	GLuint projectionID;
	GLuint inverseProjectionID;
	GLuint blurInverseProjectionID;

	void initialize(int screenWidth, int screenHeight);
	void resize(int screenWidth, int screenHeight);
	void render(GLuint depthTexture, const glm::mat4 &projectionMatrix) const;
	void cleanup() const;
};

#endif //SSAO_H

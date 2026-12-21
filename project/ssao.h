#ifndef SSAO_H
#define SSAO_H

#include <glad/gl.h>
#include <glm/glm.hpp>

// Darkens where surfaces meet, using only the scene's depth
struct Ssao {
	GLuint FBO;
	GLuint texture;
	GLuint blurredFBO;
	GLuint blurredTexture;

	GLuint programID;
	GLuint projectionID;
	GLuint blurProgramID;
	GLuint blurProjectionID;

	void initialize();
	void resize(int width, int height);
	void render(GLuint depthTexture, const glm::mat4 &projectionMatrix) const;
	void cleanup() const;
};

#endif //SSAO_H

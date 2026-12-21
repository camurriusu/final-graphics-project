#ifndef POSTPROCESS_H
#define POSTPROCESS_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include "bloom.h"
#include "ssao.h"

// Scene in HDR, then SSAO, bloom and tone mapping onto the screen
struct PostProcess {
	GLuint sceneFBO;
	GLuint sceneTexture;
	GLuint sceneDepthTexture;

	int width;
	int height;

	// Full-screen triangle needs a vertex array, even with no buffers
	GLuint vertexArrayID;

	GLuint programID;

	Ssao ssao;
	Bloom bloom;

	void initialize(int screenWidth, int screenHeight);
	void resize(int screenWidth, int screenHeight);
	void beginScene() const;
	void render(const glm::mat4 &projectionMatrix) const;
	void cleanup() const;
};

#endif //POSTPROCESS_H

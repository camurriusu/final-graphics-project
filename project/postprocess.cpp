#include "postprocess.h"
#include "settings.h"
#include <render/shader.h>
#include <render/texture.h>

#include <iostream>

void PostProcess::initialize(const int screenWidth, const int screenHeight) {
	glGenVertexArrays(1, &vertexArrayID);
	glGenFramebuffers(1, &sceneFBO);

	programID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/final.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;

	// Texture units never change, so set them once
	glUseProgram(programID);
	glUniform1i(glGetUniformLocation(programID, "sceneTexture"), 0);
	glUniform1i(glGetUniformLocation(programID, "ssaoTexture"), 1);
	glUniform1i(glGetUniformLocation(programID, "bloomTexture"), 2);

	ssao.initialize();
	bloom.initialize();
	resize(screenWidth, screenHeight);
}

// Make textures match the window size
void PostProcess::resize(const int screenWidth, const int screenHeight) {
	width = screenWidth;
	height = screenHeight;
	glDeleteTextures(1, &sceneTexture);
	glDeleteTextures(1, &sceneDepthTexture);

	sceneTexture = CreateScreenTexture(width, height, GL_RGBA16F);

	// Depth as a texture, so SSAO can read it
	glGenTextures(1, &sceneDepthTexture);
	glBindTexture(GL_TEXTURE_2D, sceneDepthTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneTexture, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneDepthTexture, 0);

	// Half size is enough for soft effects
	ssao.resize(width / 2, height / 2);
	bloom.resize(width / 2, height / 2);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// Draw the scene into the HDR texture after this
void PostProcess::beginScene() const {
	glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
	glViewport(0, 0, width, height);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void PostProcess::render(const glm::mat4 &projectionMatrix) const {
	glDisable(GL_DEPTH_TEST);
	glBindVertexArray(vertexArrayID);

	glViewport(0, 0, width / 2, height / 2);
	if (settings.ssao == 1.0f)
		ssao.render(sceneDepthTexture, projectionMatrix);
	if (settings.bloom == 1.0f)
		bloom.render(sceneTexture);

	// Put everything together on the screen
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, width, height);
	glUseProgram(programID);
	const GLuint textures[3] = {sceneTexture, ssao.blurredTexture, bloom.textures[0]};
	BindTextures(textures, 3);
	SetUniform(programID, "ssaoAmount", settings.ssao);
	SetUniform(programID, "bloomStrength", settings.bloom * settings.bloomStrength);
	SetUniform(programID, "exposure", settings.exposure);
	SetUniform(programID, "gamma", settings.gamma);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	glBindVertexArray(0);
	glEnable(GL_DEPTH_TEST);
}

void PostProcess::cleanup() const {
	ssao.cleanup();
	bloom.cleanup();
	glDeleteFramebuffers(1, &sceneFBO);
	glDeleteTextures(1, &sceneTexture);
	glDeleteTextures(1, &sceneDepthTexture);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteProgram(programID);
}

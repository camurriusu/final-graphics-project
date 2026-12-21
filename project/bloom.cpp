#include "bloom.h"
#include <render/shader.h>

#include <iostream>

// Only parts brighter than this glow
static constexpr float BLOOM_THRESHOLD = 2.0f;
static constexpr float BLOOM_STRENGTH = 1.6f;

// Horizontal and vertical blur passes
static constexpr int BLUR_PASSES = 4;

static GLuint CreateColorTexture(const int w, const int h) {
	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
	return texture;
}

void Bloom::initialize(const int screenWidth, const int screenHeight) {
	glGenVertexArrays(1, &vertexArrayID);

	brightProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/bright.frag");
	blurProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/blur.frag");
	finalProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/final.frag");
	if (brightProgramID == 0 || blurProgramID == 0 || finalProgramID == 0)
		std::cerr << "Failed to load bloom shaders." << std::endl;

	thresholdID = glGetUniformLocation(brightProgramID, "threshold");
	directionID = glGetUniformLocation(blurProgramID, "direction");
	strengthID = glGetUniformLocation(finalProgramID, "strength");

	glGenFramebuffers(1, &sceneFBO);
	glGenFramebuffers(2, blurFBOs);
	sceneTexture = 0;
	sceneDepthTexture = 0;
	blurTextures[0] = blurTextures[1] = 0;
	resize(screenWidth, screenHeight);
}

// Make textures match the window size
void Bloom::resize(const int screenWidth, const int screenHeight) {
	width = screenWidth;
	height = screenHeight;
	glDeleteTextures(1, &sceneTexture);
	glDeleteTextures(1, &sceneDepthTexture);
	glDeleteTextures(2, blurTextures);

	// Scene colour and depth
	sceneTexture = CreateColorTexture(width, height);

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

	// Half size is enough for a blur
	for (int i = 0; i < 2; ++i) {
		blurTextures[i] = CreateColorTexture(width / 2, height / 2);
		glBindFramebuffer(GL_FRAMEBUFFER, blurFBOs[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blurTextures[i], 0);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// Draw the scene into the HDR texture after this
void Bloom::beginScene() const {
	glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
	glViewport(0, 0, width, height);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

// Find bright parts, blur them, and add them to the scene on screen, darkened by SSAO
void Bloom::render(const GLuint ssaoTexture) const {
	glDisable(GL_DEPTH_TEST);
	glBindVertexArray(vertexArrayID);
	glActiveTexture(GL_TEXTURE0);

	// Bright parts at half size
	glBindFramebuffer(GL_FRAMEBUFFER, blurFBOs[0]);
	glViewport(0, 0, width / 2, height / 2);
	glUseProgram(brightProgramID);
	glUniform1f(thresholdID, BLOOM_THRESHOLD);
	glBindTexture(GL_TEXTURE_2D, sceneTexture);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// Blur horizontally into the other texture, then vertically back
	glUseProgram(blurProgramID);
	for (int i = 0; i < BLUR_PASSES; ++i) {
		glBindFramebuffer(GL_FRAMEBUFFER, blurFBOs[1]);
		glUniform2f(directionID, 1.0f, 0.0f);
		glBindTexture(GL_TEXTURE_2D, blurTextures[0]);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		glBindFramebuffer(GL_FRAMEBUFFER, blurFBOs[0]);
		glUniform2f(directionID, 0.0f, 1.0f);
		glBindTexture(GL_TEXTURE_2D, blurTextures[1]);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}

	// Scene plus glow, then tone mapping and gamma, onto the screen
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, width, height);
	glUseProgram(finalProgramID);
	glUniform1f(strengthID, BLOOM_STRENGTH);
	glUniform1i(glGetUniformLocation(finalProgramID, "sceneTexture"), 0);
	glUniform1i(glGetUniformLocation(finalProgramID, "bloomTexture"), 1);
	glUniform1i(glGetUniformLocation(finalProgramID, "ssaoTexture"), 2);
	glBindTexture(GL_TEXTURE_2D, sceneTexture);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, blurTextures[0]);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, ssaoTexture);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	glActiveTexture(GL_TEXTURE0);
	glBindVertexArray(0);
	glEnable(GL_DEPTH_TEST);
}

void Bloom::cleanup() const {
	glDeleteFramebuffers(1, &sceneFBO);
	glDeleteTextures(1, &sceneTexture);
	glDeleteTextures(1, &sceneDepthTexture);
	glDeleteFramebuffers(2, blurFBOs);
	glDeleteTextures(2, blurTextures);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteProgram(brightProgramID);
	glDeleteProgram(blurProgramID);
	glDeleteProgram(finalProgramID);
}

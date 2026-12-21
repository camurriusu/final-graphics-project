#include "ssao.h"
#include <render/shader.h>

#include <glm/gtc/matrix_transform.hpp>

#include <iostream>
#include <random>

static GLuint CreateOcclusionTexture(const int w, const int h) {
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

void Ssao::initialize(const int screenWidth, const int screenHeight) {
	glGenVertexArrays(1, &vertexArrayID);

	ssaoProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/ssao.frag");
	blurProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/ssaoblur.frag");
	if (ssaoProgramID == 0 || blurProgramID == 0)
		std::cerr << "Failed to load SSAO shaders." << std::endl;

	projectionID = glGetUniformLocation(ssaoProgramID, "projection");
	inverseProjectionID = glGetUniformLocation(ssaoProgramID, "inverseProjection");
	samplesID = glGetUniformLocation(ssaoProgramID, "samples");

	// Random points in a half sphere pointing up, more of them close to the centre,
	// and never almost flat against the surface, where tiny creases would count as hidden
	std::mt19937 gen(1);
	std::uniform_real_distribution<float> random(0.0f, 1.0f);
	for (int i = 0; i < SSAO_SAMPLES; ++i) {
		glm::vec3 sample(random(gen) * 2.0f - 1.0f, random(gen) * 2.0f - 1.0f, 0.15f + 0.85f * random(gen));
		sample = glm::normalize(sample) * random(gen);
		float scale = float(i) / SSAO_SAMPLES;
		samples[i] = sample * (0.1f + 0.9f * scale * scale);
	}

	glGenFramebuffers(2, FBOs);
	textures[0] = textures[1] = 0;
	resize(screenWidth, screenHeight);
}

// Make textures match the window size
void Ssao::resize(const int screenWidth, const int screenHeight) {
	width = screenWidth / 2;
	height = screenHeight / 2;
	glDeleteTextures(2, textures);
	for (int i = 0; i < 2; ++i) {
		textures[i] = CreateOcclusionTexture(width, height);
		glBindFramebuffer(GL_FRAMEBUFFER, FBOs[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures[i], 0);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// Work out occlusion from the scene's depth, then blur it, result in textures[1]
void Ssao::render(const GLuint depthTexture, const glm::mat4 &projectionMatrix) const {
	glDisable(GL_DEPTH_TEST);
	glBindVertexArray(vertexArrayID);
	glViewport(0, 0, width, height);
	glActiveTexture(GL_TEXTURE0);

	glBindFramebuffer(GL_FRAMEBUFFER, FBOs[0]);
	glUseProgram(ssaoProgramID);
	const glm::mat4 inverseProjection = glm::inverse(projectionMatrix);
	glUniformMatrix4fv(projectionID, 1, GL_FALSE, &projectionMatrix[0][0]);
	glUniformMatrix4fv(inverseProjectionID, 1, GL_FALSE, &inverseProjection[0][0]);
	glUniform3fv(samplesID, SSAO_SAMPLES, &samples[0][0]);
	glBindTexture(GL_TEXTURE_2D, depthTexture);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// Blur 4 x 4 to remove the pattern, keeping edges, result in textures[1]
	glUseProgram(blurProgramID);
	glBindFramebuffer(GL_FRAMEBUFFER, FBOs[1]);
	glUniformMatrix4fv(glGetUniformLocation(blurProgramID, "inverseProjection"), 1, GL_FALSE, &inverseProjection[0][0]);
	glUniform1i(glGetUniformLocation(blurProgramID, "ssaoTexture"), 0);
	glUniform1i(glGetUniformLocation(blurProgramID, "depthTexture"), 1);
	glBindTexture(GL_TEXTURE_2D, textures[0]);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, depthTexture);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glActiveTexture(GL_TEXTURE0);

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindVertexArray(0);
	glEnable(GL_DEPTH_TEST);
}

void Ssao::cleanup() const {
	glDeleteFramebuffers(2, FBOs);
	glDeleteTextures(2, textures);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteProgram(ssaoProgramID);
	glDeleteProgram(blurProgramID);
}

#include "ssao.h"
#include "bloom.h"
#include <render/shader.h>

#include <iostream>
#include <random>

static constexpr int SSAO_SAMPLES = 16;

void Ssao::initialize(const int screenWidth, const int screenHeight) {
	glGenVertexArrays(1, &vertexArrayID);

	ssaoProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/ssao.frag");
	blurProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/ssaoblur.frag");
	if (ssaoProgramID == 0 || blurProgramID == 0)
		std::cerr << "Failed to load SSAO shaders." << std::endl;

	projectionID = glGetUniformLocation(ssaoProgramID, "projection");
	inverseProjectionID = glGetUniformLocation(ssaoProgramID, "inverseProjection");
	blurInverseProjectionID = glGetUniformLocation(blurProgramID, "inverseProjection");

	// Random points in a half sphere, more of them close to the centre
	glm::vec3 samples[SSAO_SAMPLES];
	std::mt19937 gen(1);
	std::uniform_real_distribution<float> random(0.0f, 1.0f);
	for (int i = 0; i < SSAO_SAMPLES; ++i) {
		// Keep away from the surface, so tiny creases don't count
		glm::vec3 sample(random(gen) * 2.0f - 1.0f, random(gen) * 2.0f - 1.0f, 0.15f + 0.85f * random(gen));
		sample = glm::normalize(sample) * random(gen);
		float scale = float(i) / SSAO_SAMPLES;
		samples[i] = sample * (0.1f + 0.9f * scale * scale);
	}

	glUseProgram(ssaoProgramID);
	glUniform3fv(glGetUniformLocation(ssaoProgramID, "samples"), SSAO_SAMPLES, &samples[0][0]);
	glUseProgram(blurProgramID);
	glUniform1i(glGetUniformLocation(blurProgramID, "ssaoTexture"), 0);
	glUniform1i(glGetUniformLocation(blurProgramID, "depthTexture"), 1);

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
		textures[i] = CreateColorTexture(width, height);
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
	glBindTexture(GL_TEXTURE_2D, depthTexture);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// Blur 4 x 4 to remove the pattern, keeping edges, result in textures[1]
	glUseProgram(blurProgramID);
	glBindFramebuffer(GL_FRAMEBUFFER, FBOs[1]);
	glUniformMatrix4fv(blurInverseProjectionID, 1, GL_FALSE, &inverseProjection[0][0]);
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

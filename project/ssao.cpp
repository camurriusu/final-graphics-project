#include "ssao.h"
#include "settings.h"
#include <render/shader.h>
#include <render/texture.h>

#include <cmath>
#include <iostream>

// Same as in ssao.frag
static constexpr int SSAO_SAMPLES = 16;

void Ssao::initialize() {
	glGenFramebuffers(1, &FBO);
	glGenFramebuffers(1, &blurredFBO);

	programID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/ssao.frag", "../project/shader/viewdistance.frag");
	blurProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/ssaoblur.frag", "../project/shader/viewdistance.frag");
	if (programID == 0 || blurProgramID == 0)
		std::cerr << "Failed to load SSAO shaders." << std::endl;

	projectionID = glGetUniformLocation(programID, "projection");
	blurProjectionID = glGetUniformLocation(blurProgramID, "projection");

	// Points in a half sphere, on a spiral that moves outwards
	glm::vec3 samples[SSAO_SAMPLES];
	for (int i = 0; i < SSAO_SAMPLES; ++i) {
		const float step = (i + 0.5f) / SSAO_SAMPLES;

		// Golden angle, so points never line up
		const float angle = i * 2.4f;

		// Go through all heights 5 times, but keep away from the surface so tiny creases don't count
		const float height = 0.15f + 0.8f * glm::fract(step * 5.0f);
		const float width = std::sqrt(1.0f - height * height);

		// Squared to have more points close to the centre
		samples[i] = glm::vec3(width * cos(angle), width * sin(angle), height) * step * step;
	}

	// These never change, so set them once
	glUseProgram(programID);
	glUniform3fv(glGetUniformLocation(programID, "samples"), SSAO_SAMPLES, &samples[0][0]);
	glUniform1i(glGetUniformLocation(programID, "depthTexture"), 0);
	glUseProgram(blurProgramID);
	glUniform1i(glGetUniformLocation(blurProgramID, "depthTexture"), 0);
	glUniform1i(glGetUniformLocation(blurProgramID, "ssaoTexture"), 1);
}

void Ssao::resize(const int width, const int height) {
	glDeleteTextures(1, &texture);
	glDeleteTextures(1, &blurredTexture);

	texture = CreateScreenTexture(width, height, GL_R8);
	glBindFramebuffer(GL_FRAMEBUFFER, FBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);

	blurredTexture = CreateScreenTexture(width, height, GL_R8);
	glBindFramebuffer(GL_FRAMEBUFFER, blurredFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blurredTexture, 0);
}

// Work out occlusion, then blur it, called by PostProcess
void Ssao::render(const GLuint depthTexture, const glm::mat4 &projectionMatrix) const {
	const GLuint textures[2] = {depthTexture, texture};
	BindTextures(textures, 1);

	glBindFramebuffer(GL_FRAMEBUFFER, FBO);
	glUseProgram(programID);
	glUniformMatrix4fv(projectionID, 1, GL_FALSE, &projectionMatrix[0][0]);
	SetUniform(programID, "radius", settings.ssaoRadius);
	SetUniform(programID, "strength", settings.ssaoStrength);
	SetUniform(programID, "bias", settings.ssaoBias);
	SetUniform(programID, "biasPerUnit", settings.ssaoBiasPerUnit);
	SetUniform(programID, "fadeStart", settings.ssaoFadeStart);
	SetUniform(programID, "fadeEnd", settings.ssaoFadeEnd);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	BindTextures(textures, 2);
	glBindFramebuffer(GL_FRAMEBUFFER, blurredFBO);
	glUseProgram(blurProgramID);
	glUniformMatrix4fv(blurProjectionID, 1, GL_FALSE, &projectionMatrix[0][0]);
	glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Ssao::cleanup() const {
	glDeleteFramebuffers(1, &FBO);
	glDeleteFramebuffers(1, &blurredFBO);
	glDeleteTextures(1, &texture);
	glDeleteTextures(1, &blurredTexture);
	glDeleteProgram(programID);
	glDeleteProgram(blurProgramID);
}

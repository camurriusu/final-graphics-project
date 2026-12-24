#include "bloom.h"
#include "settings.h"
#include <render/shader.h>
#include <render/texture.h>

#include <iostream>

void Bloom::initialize() {
	glGenFramebuffers(2, FBOs);

	brightProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/bright.frag");
	blurProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/blur.frag");
	if (brightProgramID == 0 || blurProgramID == 0)
		std::cerr << "Failed to load bloom shaders." << std::endl;

	directionID = glGetUniformLocation(blurProgramID, "direction");
}

void Bloom::resize(const int width, const int height) {
	glDeleteTextures(2, textures);
	for (int i = 0; i < 2; ++i) {
		textures[i] = CreateScreenTexture(width, height, GL_RGBA16F);
		glBindFramebuffer(GL_FRAMEBUFFER, FBOs[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures[i], 0);
	}
}

// Find bright parts of the scene and blur them, called by PostProcess
void Bloom::render(const GLuint sceneTexture) const {
	glActiveTexture(GL_TEXTURE0);

	glBindFramebuffer(GL_FRAMEBUFFER, FBOs[0]);
	glUseProgram(brightProgramID);
	SetUniform(brightProgramID, "threshold", settings.bloomThreshold);
	glBindTexture(GL_TEXTURE_2D, sceneTexture);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	// Blur horizontally into the other texture, then vertically back
	glUseProgram(blurProgramID);
	for (int i = 0; i < int(settings.bloomPasses); ++i) {
		glBindFramebuffer(GL_FRAMEBUFFER, FBOs[1]);
		glUniform2f(directionID, 1.0f, 0.0f);
		glBindTexture(GL_TEXTURE_2D, textures[0]);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		glBindFramebuffer(GL_FRAMEBUFFER, FBOs[0]);
		glUniform2f(directionID, 0.0f, 1.0f);
		glBindTexture(GL_TEXTURE_2D, textures[1]);
		glDrawArrays(GL_TRIANGLES, 0, 3);
	}
}

void Bloom::cleanup() const {
	glDeleteFramebuffers(2, FBOs);
	glDeleteTextures(2, textures);
	glDeleteProgram(brightProgramID);
	glDeleteProgram(blurProgramID);
}

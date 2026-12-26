#include "softshadows.h"
#include "settings.h"
#include <render/shader.h>
#include <render/texture.h>

#include <cmath>
#include <iostream>

void SoftShadows::initialize(const int screenWidth, const int screenHeight) {
	glGenVertexArrays(1, &vertexArrayID);
	glGenFramebuffers(1, &FBO);
	glGenFramebuffers(1, &blurredFBO);

	// Same blur as SSAO, since both use a repeating 4 x 4 pattern
	programID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/softshadows.frag", "../project/shader/common.frag", "../project/shader/trace.frag");
	blurProgramID = LoadShadersFromFile("../project/shader/quad.vert", "../project/shader/ssaoblur.frag", "../project/shader/viewdistance.frag");
	if (programID == 0 || blurProgramID == 0)
		std::cerr << "Failed to load soft shadow shaders." << std::endl;

	// Texture units never change, so set them once
	glUseProgram(programID);
	glUniform1i(glGetUniformLocation(programID, "depthTexture"), 0);
	glUseProgram(blurProgramID);
	glUniform1i(glGetUniformLocation(blurProgramID, "depthTexture"), 0);
	glUniform1i(glGetUniformLocation(blurProgramID, "ssaoTexture"), 1);

	resize(screenWidth, screenHeight);
}

// Make textures match the window size
void SoftShadows::resize(const int screenWidth, const int screenHeight) {
	width = screenWidth;
	height = screenHeight;
	glDeleteTextures(1, &texture);
	glDeleteTextures(1, &blurredTexture);

	texture = CreateScreenTexture(width, height, GL_R8);
	glBindFramebuffer(GL_FRAMEBUFFER, FBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);

	blurredTexture = CreateScreenTexture(width, height, GL_R8);
	glBindFramebuffer(GL_FRAMEBUFFER, blurredFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blurredTexture, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// Trace rays towards the sun, then blur the result
void SoftShadows::render(const GLuint depthTexture, const glm::mat4 &projectionMatrix, const glm::mat4 &viewMatrix, const Lighting &lighting, const RayTracer &rayTracer, const Terrain &terrain) const {
	glDisable(GL_DEPTH_TEST);
	glBindVertexArray(vertexArrayID);
	glViewport(0, 0, width, height);

	glBindFramebuffer(GL_FRAMEBUFFER, FBO);
	glUseProgram(programID);
	glUniformMatrix4fv(glGetUniformLocation(programID, "projection"), 1, GL_FALSE, &projectionMatrix[0][0]);
	glUniformMatrix4fv(glGetUniformLocation(programID, "view"), 1, GL_FALSE, &viewMatrix[0][0]);
	SetUniform(programID, "sunSize", std::tan(glm::radians(settings.sunRadius)));
	SetUniform(programID, "raysPerPixel", settings.shadowRays);
	lighting.setUniforms(programID);
	rayTracer.setUniforms(programID, terrain);
	const GLuint textures[2] = {depthTexture, texture};
	BindTextures(textures, 1);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	glBindFramebuffer(GL_FRAMEBUFFER, blurredFBO);
	glUseProgram(blurProgramID);
	glUniformMatrix4fv(glGetUniformLocation(blurProgramID, "projection"), 1, GL_FALSE, &projectionMatrix[0][0]);
	BindTextures(textures, 2);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	glBindVertexArray(0);
	glEnable(GL_DEPTH_TEST);
}

void SoftShadows::cleanup() const {
	glDeleteFramebuffers(1, &FBO);
	glDeleteFramebuffers(1, &blurredFBO);
	glDeleteTextures(1, &texture);
	glDeleteTextures(1, &blurredTexture);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteProgram(programID);
	glDeleteProgram(blurProgramID);
}

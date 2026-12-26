#include "lighting.h"
#include "settings.h"
#include <render/shader.h>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

// Same depth range for all maps, so near map still sees hills far towards the sun
static constexpr float DEPTH_MARGIN = 50.0f;

// First texture unit used here, objects use the ones below
static constexpr int FIRST_TEXTURE_UNIT = 11;

void Lighting::initialize(const GLuint skyTexture) {
	skyTextureID = skyTexture;

	// Create depth texture and FBO for each shadow map
	glGenTextures(SHADOW_MAPS, depthTextures);
	glGenFramebuffers(SHADOW_MAPS, depthFBOs);
	for (int i = 0; i < SHADOW_MAPS; ++i) {
		// Gets its real size when first drawn
		shadowSizes[i] = 0;

		glBindTexture(GL_TEXTURE_2D, depthTextures[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT16, 1, 1, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		// Lookups return the depth comparison, smoothed between pixels
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
		const GLfloat borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
		glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

		// Attach texture as depth buffer
		glBindFramebuffer(GL_FRAMEBUFFER, depthFBOs[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTextures[i], 0);
		glDrawBuffer(GL_NONE);
		glReadBuffer(GL_NONE);
	}
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// Once per frame, before anything is drawn
void Lighting::update(const glm::vec3 &position) {
	cameraPosition = position;

	const float height = glm::radians(settings.sunHeight);
	const float side = glm::radians(settings.sunSide);
	sunDirection = glm::vec3(cos(height) * cos(side), sin(height), cos(height) * sin(side));
}

// After settings change, all maps count as too far away to keep
void Lighting::redrawShadowMaps() {
	for (glm::vec3 &centre : shadowCentres)
		centre = glm::vec3(1e9f);
}

// Centre a shadow map on a position, then draw depth into it. False if the last one can be kept
bool Lighting::beginShadowMap(const int map, const glm::vec3 &position) {
	const int sizes[SHADOW_MAPS] = {int(settings.nearShadowSize), int(settings.farShadowSize), int(settings.droneShadowSize)};
	const float halfSizes[SHADOW_MAPS] = {settings.nearShadowRange, settings.fogEnd(), settings.droneShadowRange};
	const int size = sizes[map];
	const float halfSize = halfSizes[map];

	// Terrain and boulders never move, so their maps are only redrawn after moving some distance
	if (map != DRONE_SHADOW && size == shadowSizes[map] && glm::distance(position, shadowCentres[map]) < settings.shadowRedrawDistance)
		return false;
	shadowCentres[map] = position;

	if (size != shadowSizes[map]) {
		shadowSizes[map] = size;
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, depthTextures[map]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT16, size, size, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	}

	// Fixed direction so the view never rotates
	const glm::mat4 lightView = glm::lookAt(sunDirection, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	const glm::vec3 centre = glm::vec3(lightView * glm::vec4(position, 1.0f));

	// Snap to texels to stop flickering
	const float texel = 2.0f * halfSize / size;
	const float x = std::floor(centre.x / texel) * texel;
	const float y = std::floor(centre.y / texel) * texel;

	const float depth = settings.fogEnd() + std::abs(settings.hillHeight) + DEPTH_MARGIN;
	const glm::mat4 lightProjection = glm::ortho(
		x - halfSize, x + halfSize,
		y - halfSize, y + halfSize,
		-centre.z - depth, -centre.z + depth);
	lightMatrices[map] = lightProjection * lightView;

	glBindFramebuffer(GL_FRAMEBUFFER, depthFBOs[map]);
	glViewport(0, 0, size, size);
	glClear(GL_DEPTH_BUFFER_BIT);
	return true;
}

// Set the uniforms of common.frag, program must be in use
void Lighting::setUniforms(const GLuint programID) const {
	glUniform3fv(glGetUniformLocation(programID, "sunDirection"), 1, &sunDirection[0]);
	glUniform3fv(glGetUniformLocation(programID, "sunIntensity"), 1, &settings.sunColor[0]);
	glUniform3fv(glGetUniformLocation(programID, "ambient"), 1, &settings.skyLight[0]);
	glUniform3fv(glGetUniformLocation(programID, "cameraPosition"), 1, &cameraPosition[0]);
	SetUniform(programID, "specularIntensity", settings.specularIntensity);
	SetUniform(programID, "schlickFresnel", settings.schlickFresnel);
	SetUniform(programID, "smithGeometry", settings.smithGeometry);
	SetUniform(programID, "fogDistance", settings.viewDistance);
	SetUniform(programID, "fogFade", settings.fogLength);
	SetUniform(programID, "fogColorHeight", settings.fogColorHeight);
	glUniformMatrix4fv(glGetUniformLocation(programID, "lightSpaceMatrices"), SHADOW_MAPS, GL_FALSE, &lightMatrices[0][0][0]);

	SetUniform(programID, "shadowsOn", settings.shadows);
	SetUniform(programID, "tracedShadows", settings.shadows * settings.tracedShadows);
	SetUniform(programID, "nearShadowBias", settings.nearShadowBias);
	SetUniform(programID, "farShadowBias", settings.farShadowBias);
	SetUniform(programID, "maxBiasScale", settings.maxBiasScale);
	SetUniform(programID, "shadowBlur", settings.shadowBlur);

	const char *samplerNames[5] = {"softShadowTexture", "skyTexture", "shadowMaps[0]", "shadowMaps[1]", "shadowMaps[2]"};
	const GLuint textures[5] = {softShadowTextureID, skyTextureID, depthTextures[0], depthTextures[1], depthTextures[2]};
	for (int i = 0; i < 5; ++i) {
		glActiveTexture(GL_TEXTURE0 + FIRST_TEXTURE_UNIT + i);
		glBindTexture(GL_TEXTURE_2D, textures[i]);
		glUniform1i(glGetUniformLocation(programID, samplerNames[i]), FIRST_TEXTURE_UNIT + i);
	}
}

void Lighting::cleanup() const {
	glDeleteFramebuffers(SHADOW_MAPS, depthFBOs);
	glDeleteTextures(SHADOW_MAPS, depthTextures);
}

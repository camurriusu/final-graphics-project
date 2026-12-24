#include "lighting.h"
#include "terrain.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

static constexpr int SHADOW_MAP_SIZES[SHADOW_MAPS] = {4096, 8192, 512};
static constexpr float SHADOW_HALF_SIZES[SHADOW_MAPS] = {150.0f, FOG_END, 10.0f};

// Terrain and boulders never move, so their maps are only redrawn after moving this far
static constexpr float SHADOW_REDRAW_DISTANCES[SHADOW_MAPS] = {20.0f, 20.0f, 0.0f};

// Same depth range for all maps, so near map still sees hills far towards the sun
static constexpr float HILL_HEIGHT_MARGIN = 200.0f;
static constexpr float SHADOW_DEPTH = FOG_END + HILL_HEIGHT_MARGIN;

// First texture unit used here, objects use the ones below
static constexpr int FIRST_TEXTURE_UNIT = 12;

void Lighting::initialize(const GLuint skyTexture) {
	// Sun direction taken from skybox
	sunDirection = glm::normalize(glm::vec3(0.16f, 0.47f, 0.87f));
	sunIntensity = glm::vec3(5.0f, 4.8f, 4.5f);
	skyTextureID = skyTexture;

	// Create depth texture and FBO for each shadow map
	glGenTextures(SHADOW_MAPS, depthTextures);
	glGenFramebuffers(SHADOW_MAPS, depthFBOs);
	for (int i = 0; i < SHADOW_MAPS; ++i) {
		// Far away, so every map is drawn in the first frame
		shadowCentres[i] = glm::vec3(1e9f);

		glBindTexture(GL_TEXTURE_2D, depthTextures[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT16, SHADOW_MAP_SIZES[i], SHADOW_MAP_SIZES[i], 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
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

// Centre a shadow map on a position, then draw depth into it. False if the last one can be kept
bool Lighting::beginShadowMap(const int map, const glm::vec3 &position) {
	if (glm::distance(position, shadowCentres[map]) < SHADOW_REDRAW_DISTANCES[map])
		return false;
	shadowCentres[map] = position;

	// Fixed direction so the view never rotates
	const glm::mat4 lightView = glm::lookAt(sunDirection, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	const glm::vec3 centre = glm::vec3(lightView * glm::vec4(position, 1.0f));

	// Snap to texels to stop flickering
	const float halfSize = SHADOW_HALF_SIZES[map];
	const float texel = 2.0f * halfSize / SHADOW_MAP_SIZES[map];
	const float x = std::floor(centre.x / texel) * texel;
	const float y = std::floor(centre.y / texel) * texel;

	const glm::mat4 lightProjection = glm::ortho(
		x - halfSize, x + halfSize,
		y - halfSize, y + halfSize,
		-centre.z - SHADOW_DEPTH, -centre.z + SHADOW_DEPTH);
	lightMatrices[map] = lightProjection * lightView;

	glBindFramebuffer(GL_FRAMEBUFFER, depthFBOs[map]);
	glViewport(0, 0, SHADOW_MAP_SIZES[map], SHADOW_MAP_SIZES[map]);
	glClear(GL_DEPTH_BUFFER_BIT);
	return true;
}

// Set the uniforms of common.frag, program must be in use
void Lighting::setUniforms(const GLuint programID) const {
	glUniform3fv(glGetUniformLocation(programID, "sunDirection"), 1, &sunDirection[0]);
	glUniform3fv(glGetUniformLocation(programID, "sunIntensity"), 1, &sunIntensity[0]);
	glUniform3fv(glGetUniformLocation(programID, "cameraPosition"), 1, &cameraPosition[0]);
	glUniform1f(glGetUniformLocation(programID, "fogDistance"), VIEW_DISTANCE);
	glUniform1f(glGetUniformLocation(programID, "fogFade"), FOG_FADE);
	glUniformMatrix4fv(glGetUniformLocation(programID, "lightSpaceMatrices"), SHADOW_MAPS, GL_FALSE, &lightMatrices[0][0][0]);

	const char *samplerNames[4] = {"skyTexture", "shadowMaps[0]", "shadowMaps[1]", "shadowMaps[2]"};
	const GLuint textures[4] = {skyTextureID, depthTextures[0], depthTextures[1], depthTextures[2]};
	for (int i = 0; i < 4; ++i) {
		glActiveTexture(GL_TEXTURE0 + FIRST_TEXTURE_UNIT + i);
		glBindTexture(GL_TEXTURE_2D, textures[i]);
		glUniform1i(glGetUniformLocation(programID, samplerNames[i]), FIRST_TEXTURE_UNIT + i);
	}
}

void Lighting::cleanup() const {
	glDeleteFramebuffers(SHADOW_MAPS, depthFBOs);
	glDeleteTextures(SHADOW_MAPS, depthTextures);
}

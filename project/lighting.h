#ifndef LIGHTING_H
#define LIGHTING_H

#include <glad/gl.h>
#include <glm/glm.hpp>

// Near shadow map is detailed, far map covers until fog is full
constexpr int SHADOW_CASCADES = 2;

// Sun, shadow maps, sky and fog, shared by everything in the scene
struct Lighting {
	glm::vec3 sunDirection;
	glm::vec3 sunIntensity;
	glm::vec3 cameraPosition;
	GLuint skyTextureID;

	// Shadow mapping
	GLuint depthFBOs[SHADOW_CASCADES];
	GLuint depthTextures[SHADOW_CASCADES];
	glm::mat4 lightMatrices[SHADOW_CASCADES];

	void initialize(GLuint skyTexture);
	void update(const glm::vec3 &cameraPosition);
	void beginShadowMap(int cascade) const;
	void setUniforms(GLuint programID) const;
	void cleanup() const;
};

#endif //LIGHTING_H

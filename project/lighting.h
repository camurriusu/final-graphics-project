#ifndef LIGHTING_H
#define LIGHTING_H

#include <glad/gl.h>
#include <glm/glm.hpp>

// Near shadow map is detailed, far map covers until fog is full
constexpr int SHADOW_CASCADES = 2;

// The drone moves, so it has its own small shadow map after those
constexpr int DRONE_SHADOW = SHADOW_CASCADES;
constexpr int SHADOW_MAPS = SHADOW_CASCADES + 1;

// Sun, shadow maps, sky and fog, shared by everything in the scene
struct Lighting {
	glm::vec3 sunDirection;
	glm::vec3 cameraPosition;
	GLuint skyTextureID;

	// Ray traced shadows of every pixel on the screen
	GLuint softShadowTextureID;

	// Shadow mapping
	GLuint depthFBOs[SHADOW_MAPS];
	GLuint depthTextures[SHADOW_MAPS];
	glm::mat4 lightMatrices[SHADOW_MAPS];
	glm::vec3 shadowCentres[SHADOW_MAPS];
	int shadowSizes[SHADOW_MAPS];

	void initialize(GLuint skyTexture);
	void update(const glm::vec3 &position);
	void redrawShadowMaps();
	bool beginShadowMap(int map, const glm::vec3 &position);
	void setUniforms(GLuint programID) const;
	void cleanup() const;
};

#endif //LIGHTING_H

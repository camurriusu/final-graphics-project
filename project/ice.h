#ifndef ICE_H
#define ICE_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include "lighting.h"
#include "raytracer.h"
#include "terrain.h"

constexpr int ICE_TEXTURES = 6;

struct Ice {
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint indexBufferID;

	// Colours, normal maps and roughness maps
	GLuint textureIDs[ICE_TEXTURES];

	GLuint mvpMatrixID;
	GLuint modelOffsetID;
	GLuint programID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;
	GLuint depthModelOffsetID;

	void initialize();
	void renderDepth(const glm::mat4 &cameraMatrix, const Lighting &lighting, const Terrain &terrain) const;
	void drawSquares(GLuint offsetID, const Lighting &lighting, const Terrain &terrain) const;
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting, const Terrain &terrain, const RayTracer &rayTracer) const;
	void cleanup() const;
};

#endif //ICE_H

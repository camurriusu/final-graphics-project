#ifndef SOFTSHADOWS_H
#define SOFTSHADOWS_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include "lighting.h"
#include "raytracer.h"
#include "terrain.h"

// Ray traced sun shadows for every pixel, using the scene's depth
struct SoftShadows {
	GLuint FBO;
	GLuint texture;
	GLuint blurredFBO;
	GLuint blurredTexture;

	int width;
	int height;

	// Full-screen triangle needs a vertex array, even with no buffers
	GLuint vertexArrayID;

	GLuint programID;
	GLuint blurProgramID;

	void initialize(int screenWidth, int screenHeight);
	void resize(int screenWidth, int screenHeight);
	void render(GLuint depthTexture, const glm::mat4 &projectionMatrix, const glm::mat4 &viewMatrix, const Lighting &lighting, const RayTracer &rayTracer, const Terrain &terrain) const;
	void cleanup() const;
};

#endif //SOFTSHADOWS_H

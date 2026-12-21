#ifndef BLOOM_H
#define BLOOM_H

#include <glad/gl.h>

GLuint CreateColorTexture(int w, int h);

struct Bloom {
	// Scene drawn here first, in HDR
	GLuint sceneFBO;
	GLuint sceneTexture;
	GLuint sceneDepthTexture;

	// Bright parts, blurred back and forth between two textures at half size
	GLuint blurFBOs[2];
	GLuint blurTextures[2];

	int width;
	int height;

	// Full-screen triangle needs a vertex array, even with no buffers
	GLuint vertexArrayID;

	GLuint brightProgramID;
	GLuint blurProgramID;
	GLuint finalProgramID;
	GLuint directionID;

	void initialize(int screenWidth, int screenHeight);
	void resize(int screenWidth, int screenHeight);
	void beginScene() const;
	void render(GLuint ssaoTexture) const;
	void cleanup() const;
};

#endif //BLOOM_H

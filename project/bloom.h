#ifndef BLOOM_H
#define BLOOM_H

#include <glad/gl.h>

// Glow around bright parts of the scene
struct Bloom {
	// Blurred back and forth between two textures, result in the first
	GLuint FBOs[2];
	GLuint textures[2];

	GLuint brightProgramID;
	GLuint blurProgramID;
	GLuint directionID;

	void initialize();
	void resize(int width, int height);
	void render(GLuint sceneTexture) const;
	void cleanup() const;
};

#endif //BLOOM_H

//
// Created by Riccardo Riggi on 15/10/2026.
//

#ifndef SKYBOX_H
#define SKYBOX_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include "lighting.h"

struct Skybox {
	// OpenGL buffers
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint indexBufferID;
	GLuint uvBufferID;
	GLuint textureID;

	// Shader variable IDs
	GLuint mvpMatrixID;
	GLuint programID;

	void initialize();
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const;
	void cleanup() const;
};


#endif //SKYBOX_H

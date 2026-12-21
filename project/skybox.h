//
// Created by Riccardo Riggi on 15/10/2026.
//

#ifndef LAB2_SKYBOX_H
#define LAB2_SKYBOX_H

#include <glad/gl.h>
#include <glm/glm.hpp>

struct Skybox {
	// OpenGL buffers
	GLuint vertexArrayID;
	GLuint vertexBufferID;
	GLuint indexBufferID;
	GLuint uvBufferID;
	GLuint textureID;

	// Shader variable IDs
	GLuint mvpMatrixID;
	GLuint textureSamplerID;
	GLuint sunDirectionID;
	GLuint programID;

	void initialize();
	void render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection) const;
	void cleanup() const;
};


#endif //LAB2_SKYBOX_H

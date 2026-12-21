#ifndef DRONE_H
#define DRONE_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <render/model.h>

#include "lighting.h"

// Mech drone controlled by the player
struct Drone {
	Model model;

	glm::vec3 position;
	glm::mat4 modelMatrix;

	GLuint mvpMatrixID;
	GLuint modelMatrixID;
	GLuint programID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize();
	void update(float azimuth);
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const;
	void cleanup() const;
};

#endif //DRONE_H

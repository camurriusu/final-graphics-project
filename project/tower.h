#ifndef TOWER_H
#define TOWER_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <map>
#include <utility>

#include <render/model.h>

#include "lighting.h"

struct Tower {
	// False if no flat place was found
	bool placed;
	glm::vec3 position;
	glm::mat4 modelMatrix;
};

struct Towers {
	Model model;
	GLuint snowTextureID;

	// The world is split into big squares with up to one tower each
	std::map<std::pair<int, int>, Tower> squares;

	GLuint mvpMatrixID;
	GLuint modelMatrixID;
	GLuint programID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize(GLuint snowTexture);
	void update(const glm::vec3 &cameraPosition);
	void clear();
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const;
	void cleanup() const;
};

#endif //TOWER_H

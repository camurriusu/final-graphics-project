#ifndef BOULDER_H
#define BOULDER_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <map>
#include <utility>
#include <vector>

#include <render/model.h>

#include "lighting.h"

constexpr int BOULDER_MODELS = 5;

struct Boulder {
	int model;
	float length;
	glm::mat4 modelMatrix;
};

struct Boulders {
	Model models[BOULDER_MODELS];

	// Boulders in each terrain chunk near camera
	std::map<std::pair<int, int>, std::vector<Boulder>> chunks;

	GLuint mvpMatrixID;
	GLuint modelMatrixID;
	GLuint snowTextureID;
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

#endif //BOULDER_H

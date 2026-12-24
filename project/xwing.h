#ifndef XWING_H
#define XWING_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <render/model.h>

#include "drone.h"
#include "lighting.h"

// X-wing that sometimes flies past in front of the camera in a straight line
struct XWing {
	Model model;

	bool flying;
	float timeLeft;				// Until it appears, or until it is gone
	glm::vec3 position;
	glm::vec3 velocity;
	glm::mat4 modelMatrix;

	GLuint mvpMatrixID;
	GLuint modelMatrixID;
	GLuint programID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;

	void initialize();
	void startFlight(const Drone &drone, float azimuth);
	void update(const Drone &drone, float azimuth, float deltaTime);
	void renderDepth(const glm::mat4 &cameraMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const;
	void cleanup() const;
};

#endif //XWING_H

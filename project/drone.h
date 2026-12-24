#ifndef DRONE_H
#define DRONE_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <render/animation.h>
#include <render/model.h>

#include <vector>

#include "lighting.h"

// Width from claw to claw
constexpr float DRONE_LENGTH = 6.0f;

// One of the cones under the drone
struct Flame {
	bool blue;
	glm::mat4 modelMatrix;
};

// Mech drone controlled by the player
struct Drone {
	Model model;
	Model flame;
	Model blueFlame;

	Animation animation;
	float animationTime;

	glm::vec3 position;
	glm::vec3 velocity;
	glm::vec3 lean;				// Direction, length is the angle

	// Boost
	bool boosting;
	glm::vec3 boostVelocity;
	float spinTime;
	float spinStart;
	float spinAngle;

	glm::mat4 modelMatrix;

	GLuint mvpMatrixID;
	GLuint modelMatrixID;
	GLuint jointMatricesID;
	GLuint programID;

	GLuint depthProgramID;
	GLuint depthMvpMatrixID;
	GLuint depthJointMatricesID;

	GLuint flameProgramID;
	GLuint flameMvpMatrixID;
	GLuint flameBrightnessID;

	void initialize();
	void update(float azimuth, const glm::vec3 &direction, bool boost, float deltaTime);
	std::vector<Flame> placeFlames() const;
	float currentFlameBrightness() const;
	void renderDepth(const glm::mat4 &lightMatrix) const;
	void render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const;
	void renderFlames(const glm::mat4 &cameraMatrix) const;
	void cleanup() const;
};

#endif //DRONE_H

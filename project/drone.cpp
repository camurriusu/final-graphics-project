#include "drone.h"
#include "settings.h"
#include <render/shader.h>
#include <render/texture.h>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <iostream>

// Middle of the body above its position
static constexpr float BODY_CENTRE = 2.2f;

// Extra speed is added while boosting
static constexpr float SPEED = 80.0f;
static constexpr float BOOST_SPEED = 120.0f;
static constexpr float BOOST_FADE = 2.5f;

// Leaning, the brake lean gets weaker as the extra speed fades
static const float FLY_LEAN = glm::radians(45.0f);
static const float BOOST_LEAN = glm::radians(80.0f);
static const float BRAKE_LEAN = glm::radians(110.0f);
static constexpr float LEAN_SPEED = 5.0f;

// Spin at the start of a boost
static constexpr float SPINS = 2.0f;
static constexpr float SPIN_DURATION = 2.0f;
static constexpr float SPIN_RADIUS = 0.5f;
static constexpr float SPIN_STOP_SPEED = 10.0f;


// Mesh numbers in the model file. All flames have the same shape, in two colours
static constexpr int ROBOT_MESH = 0;
static constexpr int FLAME_MESH = 1;
static constexpr int BLUE_FLAME_MESH = 5;

void Drone::initialize() {
	tinygltf::Model file;
	if (!LoadModelFile(file, "../project/model/mech_drone/scene.gltf"))
		return;
	model.initialize(file, ROBOT_MESH);
	flame.initialize(file, FLAME_MESH);
	blueFlame.initialize(file, BLUE_FLAME_MESH);
	animation.initialize(file);
	animationTime = 0.0f;
	lean = glm::vec3(0.0f);
	boosting = false;
	boostVelocity = glm::vec3(0.0f);
	spinTime = 0.0f;
	spinStart = 0.0f;
	spinAngle = 0.0f;

	programID = LoadShadersFromFile("../project/shader/drone.vert", "../project/shader/model.frag", "../project/shader/common.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;
	mvpMatrixID = glGetUniformLocation(programID, "MVP");
	modelMatrixID = glGetUniformLocation(programID, "modelMatrix");
	jointMatricesID = glGetUniformLocation(programID, "jointMatrices");

	depthProgramID = LoadShadersFromFile("../project/shader/drone.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");
	depthJointMatricesID = glGetUniformLocation(depthProgramID, "jointMatrices");

	flameProgramID = LoadShadersFromFile("../project/shader/model.vert", "../project/shader/flame.frag");
	if (flameProgramID == 0) std::cerr << "Failed to load flame shaders." << std::endl;
	flameMvpMatrixID = glGetUniformLocation(flameProgramID, "MVP");
	flameBrightnessID = glGetUniformLocation(flameProgramID, "brightness");

	// Texture units never change, so set them once
	glUseProgram(programID);
	glUniform1i(glGetUniformLocation(programID, "textureSampler"), 0);
	glUniform1i(glGetUniformLocation(programID, "normalMap"), 1);
	glUniform1i(glGetUniformLocation(programID, "materialMap"), 2);
	SetUniform(programID, "hasSpecularColor", 1.0f);

	glUseProgram(flameProgramID);
	glUniform1i(glGetUniformLocation(flameProgramID, "textureSampler"), 0);
	glUniform1i(glGetUniformLocation(flameProgramID, "emissiveTexture"), 1);
}

// Rotate around an axis through a point
static glm::mat4 rotateAround(const glm::mat4 &matrix, const glm::vec3 &point, const float angle, const glm::vec3 &axis) {
	return glm::translate(glm::rotate(glm::translate(matrix, point), angle, axis), -point);
}

// Move the drone and play its animations, facing away from the camera
void Drone::update(const float azimuth, const glm::vec3 &direction, const bool boost, const float deltaTime) {
	animationTime += deltaTime;
	animation.update(animationTime);

	// Spin when a boost starts
	spinTime += deltaTime;
	if (boost && !boosting) {
		spinTime = 0.0f;
		spinStart = spinAngle;
	}
	boosting = boost;

	// If the boost stops early, turn back the short way
	const float fullTurn = 2.0f * glm::pi<float>();
	if (boosting)
		spinAngle = glm::mix(spinStart, SPINS * fullTurn, glm::smoothstep(0.0f, 1.0f, spinTime / SPIN_DURATION));
	else
		spinAngle = std::remainder(spinAngle, fullTurn) * std::exp(-SPIN_STOP_SPEED * deltaTime);

	// Extra speed builds up while boosting, then fades. Same for any frame rate
	const glm::vec3 boostTarget = boosting ? direction * BOOST_SPEED : glm::vec3(0.0f);
	boostVelocity = glm::mix(boostTarget, boostVelocity, std::exp(-BOOST_FADE * deltaTime));
	velocity = direction * SPEED + boostVelocity;
	position += velocity * deltaTime;

	// Lean towards the direction of flight, and back while braking after a boost
	glm::vec3 leanTarget = direction * (boosting ? BOOST_LEAN : FLY_LEAN);
	if (!boosting)
		leanTarget -= boostVelocity / BOOST_SPEED * BRAKE_LEAN;
	leanTarget.y = 0.0f;
	lean = glm::mix(leanTarget, lean, std::exp(-LEAN_SPEED * deltaTime));

	modelMatrix = glm::translate(glm::mat4(1.0f), position);

	const glm::vec3 up(0.0f, 1.0f, 0.0f);
	const float leanAngle = glm::length(lean);
	if (leanAngle > 0.001f)
		modelMatrix = rotateAround(modelMatrix, up * BODY_CENTRE, leanAngle, glm::cross(up, lean / leanAngle));

	// The front of the model is at -z, which is an azimuth of -90 degrees
	modelMatrix = glm::rotate(modelMatrix, -azimuth - glm::radians(90.0f), up);

	// Spin around a line beside the body and parallel to it, so all of the drone moves in the same circle
	modelMatrix = rotateAround(modelMatrix, glm::vec3(0.0f, 0.0f, SPIN_RADIUS), spinAngle, up);

	modelMatrix = glm::scale(modelMatrix, glm::vec3(DRONE_LENGTH / model.length));
}

void Drone::renderDepth(const glm::mat4 &lightMatrix) const {
	glUseProgram(depthProgramID);

	const glm::mat4 mvp = lightMatrix * modelMatrix;
	glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
	glUniformMatrix4fv(depthJointMatricesID, (GLsizei)animation.jointMatrices.size(), GL_FALSE, &animation.jointMatrices[0][0][0]);
	model.draw();
}

void Drone::render(const glm::mat4 &cameraMatrix, const Lighting &lighting) const {
	glUseProgram(programID);

	lighting.setUniforms(programID);

	const GLuint textures[3] = {model.textureID, model.normalMapID, model.materialMapID};
	BindTextures(textures, 3);

	const glm::mat4 mvp = cameraMatrix * modelMatrix;
	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
	glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, &modelMatrix[0][0]);
	glUniformMatrix4fv(jointMatricesID, (GLsizei)animation.jointMatrices.size(), GL_FALSE, &animation.jointMatrices[0][0][0]);
	model.draw();
}

// Where the animation puts each flame
std::vector<Flame> Drone::placeFlames() const {
	std::vector<Flame> flames;
	for (size_t i = 0; i < animation.nodes.size(); ++i) {
		const tinygltf::Node &node = animation.nodes[i];
		if (node.mesh >= FLAME_MESH)
			flames.push_back({node.name.find("ConeBleu") == 0, modelMatrix * animation.nodeTransforms[i]});
	}
	return flames;
}

// Brighter with more extra speed
float Drone::currentFlameBrightness() const {
	const float boostAmount = glm::length(boostVelocity) / BOOST_SPEED;
	return glm::mix(settings.flameBrightness, settings.boostFlameBrightness, boostAmount);
}

// Transparent, so draw after everything solid
void Drone::renderFlames(const glm::mat4 &cameraMatrix) const {
	glUseProgram(flameProgramID);
	glUniform1f(flameBrightnessID, currentFlameBrightness());

	// Add light on top of the scene without hiding what is behind
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);
	glDepthMask(GL_FALSE);

	for (const Flame &placed : placeFlames()) {
		const Model &cone = placed.blue ? blueFlame : flame;
		const GLuint textures[2] = {cone.textureID, cone.emissiveID};
		BindTextures(textures, 2);

		const glm::mat4 mvp = cameraMatrix * placed.modelMatrix;
		glUniformMatrix4fv(flameMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
		cone.draw();
	}

	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
}

void Drone::cleanup() const {
	model.cleanup();
	flame.cleanup();
	blueFlame.cleanup();
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
	glDeleteProgram(flameProgramID);
}

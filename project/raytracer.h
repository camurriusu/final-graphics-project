#ifndef RAYTRACER_H
#define RAYTRACER_H

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <vector>

#include "boulder.h"
#include "drone.h"
#include "terrain.h"
#include "tower.h"
#include "xwing.h"

struct Box {
	glm::vec3 lowest;
	glm::vec3 highest;
};

// Model that rays can hit
struct TracedModel {
	Box box;
	int root;					// First box of its tree in the model data
	int firstTriangle;
	int triangleCount;
	int layer;					// Its colours in the texture array
};

// Prepares the scene for the ray tracing in trace.frag
struct RayTracer {
	TracedModel boulders[BOULDER_MODELS];
	TracedModel tower;
	TracedModel xwing;

	// The drone is animated, so each part that moves is its own model
	std::vector<TracedModel> droneParts;
	std::vector<int> droneJoints;

	TracedModel flame;
	TracedModel blueFlame;
	float flameBrightness;

	// Triangles and boxes of all models, never changes
	GLuint modelDataID;

	// Where each model is now, and boxes around them
	std::vector<glm::vec4> sceneData;
	int sceneRoot;
	int firstFlame;
	GLuint sceneDataID;

	GLuint colorTexturesID;

	void initialize(const Terrain &terrain, const Boulders &boulders, const Towers &towers, const Drone &drone, const XWing &xwing);
	void update(const Boulders &boulders, const Towers &towers, const Drone &drone, const XWing &xwing, const glm::vec3 &cameraPosition);
	void setUniforms(GLuint programID, const Terrain &terrain) const;
	void cleanup() const;
};

#endif //RAYTRACER_H

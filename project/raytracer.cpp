#include "raytracer.h"
#include "settings.h"
#include <render/shader.h>

#include <algorithm>
#include <numeric>

// Numbers are stored in textures this wide, same as in trace.frag
static constexpr int DATA_WIDTH = 1024;

// Size of each layer in the texture array
static constexpr int COLOR_SIZE = 1024;

// First texture unit used here, ice uses the ones below and lighting the ones from 12
static constexpr int FIRST_TEXTURE_UNIT = 4;

// Pixels for each triangle and each placed model
static constexpr int TRIANGLE_SIZE = 6;
static constexpr int INSTANCE_SIZE = 4;

// Layers of the texture array, 5 terrain colours and the rock height come first
static constexpr int TERRAIN_COLORS = 5;
static constexpr int TERRAIN_LAYERS = TERRAIN_COLORS + 1;
static constexpr int TOWER_LAYER = TERRAIN_LAYERS + BOULDER_MODELS;
static constexpr int DRONE_LAYER = TOWER_LAYER + 1;
static constexpr int XWING_LAYER = TOWER_LAYER + 2;

// Flames have a layer for their shape and one for their light
static constexpr int FLAME_LAYER = TOWER_LAYER + 3;
static constexpr int BLUE_FLAME_LAYER = FLAME_LAYER + 2;
static constexpr int LAYERS = BLUE_FLAME_LAYER + 2;

// ---- Bounding volume hierarchy ----

// A box is split in two until it holds few items
struct Node {
	Box box;
	int first;					// First of its two halves, or first item
	int count;					// Number of items, 0 if split
	int axis;					// Direction of the split
};

static Box joinBoxes(const Box &a, const Box &b) {
	return {glm::min(a.lowest, b.lowest), glm::max(a.highest, b.highest)};
}

// Make a node for some of the items, and split it if there are too many
static void buildNode(std::vector<Node> &nodes, const int index, const std::vector<Box> &boxes, std::vector<int> &order, const int first, const int count, const int maxItems) {
	Box box = boxes[order[first]];
	for (int i = first + 1; i < first + count; ++i)
		box = joinBoxes(box, boxes[order[i]]);

	if (count <= maxItems) {
		nodes[index] = {box, first, count, 0};
		return;
	}

	// Split the longest side, with half of the items on each side
	const glm::vec3 size = box.highest - box.lowest;
	int axis = size.x > size.y ? 0 : 1;
	if (size.z > size[axis])
		axis = 2;
	const int half = count / 2;
	std::nth_element(order.begin() + first, order.begin() + first + half, order.begin() + first + count, [&](const int a, const int b) {
		return boxes[a].lowest[axis] + boxes[a].highest[axis] < boxes[b].lowest[axis] + boxes[b].highest[axis];
	});

	const int children = int(nodes.size());
	nodes[index] = {box, children, 0, axis};
	nodes.resize(nodes.size() + 2);
	buildNode(nodes, children, boxes, order, first, half, maxItems);
	buildNode(nodes, children + 1, boxes, order, first + half, count - half, maxItems);
}

// Add nodes to the data, two pixels each. Returns where the first one is
static int addNodes(std::vector<glm::vec4> &data, const std::vector<Node> &nodes, const int firstItem, const int itemSize) {
	const int root = int(data.size());
	for (const Node &node : nodes) {
		// Negative numbers are split directions
		const int first = node.count > 0 ? firstItem + node.first * itemSize : root + node.first * 2;
		const int count = node.count > 0 ? node.count : -1 - node.axis;
		data.push_back(glm::vec4(node.box.lowest, float(first)));
		data.push_back(glm::vec4(node.box.highest, float(count)));
	}
	return root;
}

// ---- Models ----

static TracedModel addModel(std::vector<glm::vec4> &data, const std::vector<Triangle> &triangles, const int layer) {
	std::vector<Box> boxes;
	for (const Triangle &triangle : triangles) {
		const glm::vec3 *p = triangle.positions;
		boxes.push_back({glm::min(p[0], glm::min(p[1], p[2])), glm::max(p[0], glm::max(p[1], p[2]))});
	}

	std::vector<int> order(triangles.size());
	std::iota(order.begin(), order.end(), 0);
	std::vector<Node> nodes(1);
	buildNode(nodes, 0, boxes, order, 0, int(order.size()), 4);

	// Triangles next to each other in a box are next to each other in the data
	const int firstTriangle = int(data.size());
	for (const int i : order) {
		const Triangle &triangle = triangles[i];
		for (int j = 0; j < 3; ++j)
			data.push_back(glm::vec4(triangle.positions[j], triangle.uvs[j].x));
		for (int j = 0; j < 3; ++j)
			data.push_back(glm::vec4(triangle.normals[j], triangle.uvs[j].y));
	}
	const int root = addNodes(data, nodes, firstTriangle, TRIANGLE_SIZE);
	return {nodes[0].box, root, firstTriangle, int(triangles.size()), layer};
}

static GLuint createDataTexture() {
	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	return texture;
}

static void uploadData(const GLuint texture, std::vector<glm::vec4> &data) {
	// Fill up the last row
	const int rows = (int(data.size()) + DATA_WIDTH - 1) / DATA_WIDTH;
	data.resize(rows * DATA_WIDTH);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, DATA_WIDTH, rows, 0, GL_RGBA, GL_FLOAT, data.data());
}

// Copy a smaller version of a texture into the array, so all fit in one texture unit
static void copyTexture(const GLuint texture, const GLuint textureArray, const int layer) {
	glBindTexture(GL_TEXTURE_2D, texture);
	int level = 0;
	int width;
	glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_WIDTH, &width);
	for (; width > COLOR_SIZE; width /= 2)
		++level;

	std::vector<unsigned char> pixels(COLOR_SIZE * COLOR_SIZE * 4);
	glGetTexImage(GL_TEXTURE_2D, level, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
	glBindTexture(GL_TEXTURE_2D_ARRAY, textureArray);
	glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, layer, COLOR_SIZE, COLOR_SIZE, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
}

void RayTracer::initialize(const Terrain &terrain, const Boulders &boulders, const Towers &towers, const Drone &drone, const XWing &xwing) {
	std::vector<glm::vec4> modelData;
	for (int i = 0; i < BOULDER_MODELS; ++i)
		this->boulders[i] = addModel(modelData, boulders.models[i].triangles, TERRAIN_LAYERS + i);
	tower = addModel(modelData, towers.model.triangles, TOWER_LAYER);
	flame = addModel(modelData, drone.flame.triangles, FLAME_LAYER);
	blueFlame = addModel(modelData, drone.blueFlame.triangles, BLUE_FLAME_LAYER);
	this->xwing = addModel(modelData, xwing.model.triangles, XWING_LAYER);

	// Split the drone by the joint that moves each triangle
	std::vector<std::vector<Triangle>> parts(drone.animation.joints.size());
	for (const Triangle &triangle : drone.model.triangles)
		parts[triangle.joint].push_back(triangle);
	for (size_t i = 0; i < parts.size(); ++i) {
		if (parts[i].empty())
			continue;
		droneParts.push_back(addModel(modelData, parts[i], DRONE_LAYER));
		droneJoints.push_back(int(i));
	}

	modelDataID = createDataTexture();
	uploadData(modelDataID, modelData);
	sceneDataID = createDataTexture();

	// Colours
	glGenTextures(1, &colorTexturesID);
	glBindTexture(GL_TEXTURE_2D_ARRAY, colorTexturesID);
	glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_SRGB8_ALPHA8, COLOR_SIZE, COLOR_SIZE, LAYERS, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	for (int i = 0; i < TERRAIN_COLORS; ++i)
		copyTexture(terrain.textureIDs[i], colorTexturesID, i);
	copyTexture(terrain.textureIDs[ROCK_HEIGHT_TEXTURE], colorTexturesID, TERRAIN_COLORS);
	for (int i = 0; i < BOULDER_MODELS; ++i)
		copyTexture(boulders.models[i].textureID, colorTexturesID, TERRAIN_LAYERS + i);
	copyTexture(towers.model.textureID, colorTexturesID, TOWER_LAYER);
	copyTexture(drone.model.textureID, colorTexturesID, DRONE_LAYER);
	copyTexture(xwing.model.textureID, colorTexturesID, XWING_LAYER);
	copyTexture(drone.flame.textureID, colorTexturesID, FLAME_LAYER);
	copyTexture(drone.flame.emissiveID, colorTexturesID, FLAME_LAYER + 1);
	copyTexture(drone.blueFlame.textureID, colorTexturesID, BLUE_FLAME_LAYER);
	copyTexture(drone.blueFlame.emissiveID, colorTexturesID, BLUE_FLAME_LAYER + 1);
	glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
}

// ---- Scene ----

// One model placed in the scene
struct Instance {
	const TracedModel *model;
	glm::mat4 modelMatrix;
	float length;
};

// Box around all corners of a model's box after moving it
static Box moveBox(const Box &box, const glm::mat4 &matrix) {
	Box moved = {glm::vec3(1e9f), glm::vec3(-1e9f)};
	for (int i = 0; i < 8; ++i) {
		const glm::vec3 corner(
			i & 1 ? box.highest.x : box.lowest.x,
			i & 2 ? box.highest.y : box.lowest.y,
			i & 4 ? box.highest.z : box.lowest.z);
		const glm::vec3 point(matrix * glm::vec4(corner, 1.0f));
		moved = joinBoxes(moved, {point, point});
	}
	return moved;
}

// Rays are moved into the space of the model, so store the inverse, by rows
static void addInverse(std::vector<glm::vec4> &data, const glm::mat4 &modelMatrix) {
	const glm::mat4 rows = glm::transpose(glm::inverse(modelMatrix));
	for (int i = 0; i < 3; ++i)
		data.push_back(rows[i]);
}

// Things move, so build the boxes around all models again every frame
void RayTracer::update(const Boulders &boulders, const Towers &towers, const Drone &drone, const XWing &xwing, const glm::vec3 &cameraPosition) {
	std::vector<Instance> instances;
	for (const auto &chunk : boulders.chunks) {
		for (const Boulder &boulder : chunk.second)
			instances.push_back({&this->boulders[boulder.model], boulder.modelMatrix, boulder.length});
	}
	for (const auto &square : towers.squares) {
		if (square.second.placed && glm::distance(square.second.position, cameraPosition) < settings.fogEnd())
			instances.push_back({&tower, square.second.modelMatrix, settings.towerHeight});
	}
	for (size_t i = 0; i < droneParts.size(); ++i)
		instances.push_back({&droneParts[i], drone.modelMatrix * drone.animation.jointMatrices[droneJoints[i]], DRONE_LENGTH});
	if (xwing.flying)
		instances.push_back({&this->xwing, xwing.modelMatrix, settings.xwingLength});

	std::vector<Box> boxes;
	for (const Instance &instance : instances)
		boxes.push_back(moveBox(instance.model->box, instance.modelMatrix));

	std::vector<int> order(instances.size());
	std::iota(order.begin(), order.end(), 0);
	std::vector<Node> nodes(1);
	buildNode(nodes, 0, boxes, order, 0, int(order.size()), 1);

	sceneData.clear();
	for (const int i : order) {
		const Instance &instance = instances[i];
		addInverse(sceneData, instance.modelMatrix);
		sceneData.push_back(glm::vec4(instance.model->root, instance.model->layer, instance.length, 0.0f));
	}
	sceneRoot = addNodes(sceneData, nodes, 0, INSTANCE_SIZE);

	// Flames are see-through, so they are kept apart, after one box around all of them
	const std::vector<Flame> flames = drone.placeFlames();
	Box flameBox = {glm::vec3(1e9f), glm::vec3(-1e9f)};
	for (const Flame &placed : flames)
		flameBox = joinBoxes(flameBox, moveBox(placed.blue ? blueFlame.box : flame.box, placed.modelMatrix));
	firstFlame = int(sceneData.size());
	sceneData.push_back(glm::vec4(flameBox.lowest, float(flames.size())));
	sceneData.push_back(glm::vec4(flameBox.highest, 0.0f));
	for (const Flame &placed : flames) {
		const TracedModel &cone = placed.blue ? blueFlame : flame;
		addInverse(sceneData, placed.modelMatrix);
		sceneData.push_back(glm::vec4(cone.firstTriangle, cone.layer, cone.triangleCount, 0.0f));
	}
	flameBrightness = drone.currentFlameBrightness();
	uploadData(sceneDataID, sceneData);
}

// Set the uniforms of trace.frag, program must be in use
void RayTracer::setUniforms(const GLuint programID, const Terrain &terrain) const {
	terrain.setMaterialUniforms(programID);
	SetUniform(programID, "hillHeight", terrain.heightScale);
	SetUniform(programID, "boulderBrightness", settings.boulderBrightness);
	SetUniform(programID, "flameBrightness", flameBrightness);
	glUniform1i(glGetUniformLocation(programID, "sceneRoot"), sceneRoot);
	glUniform1i(glGetUniformLocation(programID, "firstFlame"), firstFlame);

	const char *samplerNames[4] = {"heightMap", "modelData", "sceneData", "colorTextures"};
	const GLuint textures[4] = {terrain.heightMapID, modelDataID, sceneDataID, colorTexturesID};
	for (int i = 0; i < 4; ++i) {
		glActiveTexture(GL_TEXTURE0 + FIRST_TEXTURE_UNIT + i);
		glBindTexture(i == 3 ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D, textures[i]);
		glUniform1i(glGetUniformLocation(programID, samplerNames[i]), FIRST_TEXTURE_UNIT + i);
	}
}

void RayTracer::cleanup() const {
	glDeleteTextures(1, &modelDataID);
	glDeleteTextures(1, &sceneDataID);
	glDeleteTextures(1, &colorTexturesID);
}

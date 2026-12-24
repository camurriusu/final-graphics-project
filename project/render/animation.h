#ifndef ANIMATION_H
#define ANIMATION_H

#include <glm/glm.hpp>
#include <tiny_gltf.h>

#include <string>
#include <vector>

// Skeleton and first animation of a GLTF file
struct Animation {
	// Movement of one node, by translation, rotation or scale
	struct Channel {
		int node;
		std::string path;
		std::vector<float> times;
		std::vector<glm::vec4> values;
	};
	std::vector<Channel> channels;
	float startTime;
	float endTime;

	std::vector<tinygltf::Node> nodes;
	std::vector<int> joints;

	// Transforms the geometry into the space of the respective joint
	std::vector<glm::mat4> inverseBindMatrices;

	// Results of update
	std::vector<glm::mat4> nodeTransforms;
	std::vector<glm::mat4> jointMatrices;

	void initialize(const tinygltf::Model &model);
	void update(float time);
	void computeNodeTransform(int nodeIndex, const glm::mat4 &parentTransform);
};

#endif //ANIMATION_H

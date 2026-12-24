#include "animation.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>

// Read numbers of an accessor, up to 4 for each element
static std::vector<glm::vec4> readValues(const tinygltf::Model &model, const int accessorIndex) {
	const tinygltf::Accessor &accessor = model.accessors[accessorIndex];
	const tinygltf::BufferView &bufferView = model.bufferViews[accessor.bufferView];
	const unsigned char *data = &model.buffers[bufferView.buffer].data[bufferView.byteOffset + accessor.byteOffset];
	const int stride = accessor.ByteStride(bufferView);
	const int size = tinygltf::GetNumComponentsInType(accessor.type);

	std::vector<glm::vec4> values(accessor.count, glm::vec4(0.0f));
	for (size_t i = 0; i < accessor.count; ++i) {
		const float *element = reinterpret_cast<const float *>(data + i * stride);
		for (int j = 0; j < size; ++j)
			values[i][j] = element[j];
	}
	return values;
}

void Animation::initialize(const tinygltf::Model &model) {
	nodes = model.nodes;
	nodeTransforms.resize(nodes.size(), glm::mat4(1.0f));

	// Skeleton
	const tinygltf::Skin &skin = model.skins[0];
	joints = skin.joints;
	jointMatrices.resize(joints.size());

	const tinygltf::Accessor &accessor = model.accessors[skin.inverseBindMatrices];
	const tinygltf::BufferView &bufferView = model.bufferViews[accessor.bufferView];
	const float *matrices = reinterpret_cast<const float *>(
		&model.buffers[bufferView.buffer].data[bufferView.byteOffset + accessor.byteOffset]);
	for (size_t i = 0; i < accessor.count; ++i)
		inverseBindMatrices.push_back(glm::make_mat4(matrices + i * 16));

	// Keyframes
	const tinygltf::Animation &animation = model.animations[0];
	for (const tinygltf::AnimationChannel &source : animation.channels) {
		const tinygltf::AnimationSampler &sampler = animation.samplers[source.sampler];

		Channel channel;
		channel.node = source.target_node;
		channel.path = source.target_path;
		channel.values = readValues(model, sampler.output);
		for (const glm::vec4 &time : readValues(model, sampler.input))
			channel.times.push_back(time.x);
		channels.push_back(channel);
	}

	startTime = channels[0].times.front();
	endTime = channels[0].times.back();
}

// Move every node to its place at a time, repeating the animation
void Animation::update(const float time) {
	// The first keyframe is not always at 0
	const float animationTime = startTime + std::fmod(time, endTime - startTime);

	for (const Channel &channel : channels) {
		// Keyframes before and after this time
		const std::vector<float> &times = channel.times;
		const int found = int(std::upper_bound(times.begin(), times.end(), animationTime) - times.begin());
		const int next = std::min(found, int(times.size()) - 1);
		const int previous = std::max(next - 1, 0);

		// Some channels have a single keyframe
		float t = 0.0f;
		if (next != previous)
			t = (animationTime - times[previous]) / (times[next] - times[previous]);

		const glm::vec4 &a = channel.values[previous];
		const glm::vec4 &b = channel.values[next];
		const glm::vec4 value = glm::mix(a, b, t);

		tinygltf::Node &node = nodes[channel.node];
		if (channel.path == "translation") {
			node.translation = {value.x, value.y, value.z};
		} else if (channel.path == "scale") {
			node.scale = {value.x, value.y, value.z};
		} else if (channel.path == "rotation") {
			const glm::quat q = glm::slerp(glm::quat(a.w, a.x, a.y, a.z), glm::quat(b.w, b.x, b.y, b.z), t);
			node.rotation = {q.x, q.y, q.z, q.w};
		}
	}

	computeNodeTransform(joints[0], glm::mat4(1.0f));
	for (size_t i = 0; i < joints.size(); ++i)
		jointMatrices[i] = nodeTransforms[joints[i]] * inverseBindMatrices[i];
}

static glm::mat4 getLocalTransform(const tinygltf::Node &node) {
	if (node.matrix.size() == 16)
		return glm::make_mat4(node.matrix.data());

	glm::mat4 transform(1.0f);
	if (node.translation.size() == 3)
		transform = glm::translate(transform, glm::vec3(node.translation[0], node.translation[1], node.translation[2]));
	if (node.rotation.size() == 4)
		transform *= glm::mat4_cast(glm::quat(float(node.rotation[3]), float(node.rotation[0]), float(node.rotation[1]), float(node.rotation[2])));
	if (node.scale.size() == 3)
		transform = glm::scale(transform, glm::vec3(node.scale[0], node.scale[1], node.scale[2]));
	return transform;
}

// Each node moves with its parent
void Animation::computeNodeTransform(const int nodeIndex, const glm::mat4 &parentTransform) {
	nodeTransforms[nodeIndex] = parentTransform * getLocalTransform(nodes[nodeIndex]);

	for (const int child : nodes[nodeIndex].children)
		computeNodeTransform(child, nodeTransforms[nodeIndex]);
}

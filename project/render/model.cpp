#include "model.h"
#include "texture.h"

// GLTF model loader
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <tiny_gltf.h>

#include <glm/gtc/type_precision.hpp>

#include <algorithm>
#include <cstring>
#include <iostream>

#define BUFFER_OFFSET(i) ((char *)NULL + (i))

bool LoadModelFile(tinygltf::Model &model, const char *filename) {
	tinygltf::TinyGLTF loader;
	std::string err;
	std::string warn;

	const bool res = loader.LoadASCIIFromFile(&model, &err, &warn, filename);
	if (!res)
		std::cout << "Failed to load glTF: " << filename << " " << err << std::endl;
	return res;
}

static GLuint LoadModelTexture(const tinygltf::Model &model, const int textureIndex, const GLint format) {
	// Not every material has every texture
	if (textureIndex == -1)
		return 0;

	const tinygltf::Image &image = model.images[model.textures[textureIndex].source];
	return CreateTextureTileBox(image.image.data(), image.width, image.height, format, GL_RGBA);
}

// Read one value of a vertex attribute
template <typename T>
static T readAttribute(const tinygltf::Model &model, const tinygltf::Accessor &accessor, const size_t i) {
	const tinygltf::BufferView &view = model.bufferViews[accessor.bufferView];
	const size_t position = view.byteOffset + accessor.byteOffset + i * accessor.ByteStride(view);
	T value;
	std::memcpy(&value, &model.buffers[view.buffer].data[position], sizeof(T));
	return value;
}

static std::vector<Triangle> readTriangles(const tinygltf::Model &model, const tinygltf::Primitive &primitive) {
	const tinygltf::Accessor &indices = model.accessors[primitive.indices];
	const tinygltf::Accessor &positions = model.accessors[primitive.attributes.at("POSITION")];
	const tinygltf::Accessor &normals = model.accessors[primitive.attributes.at("NORMAL")];
	const tinygltf::Accessor &uvs = model.accessors[primitive.attributes.at("TEXCOORD_0")];
	const bool animated = primitive.attributes.count("JOINTS_0") > 0;

	std::vector<Triangle> triangles(indices.count / 3);
	for (size_t i = 0; i < triangles.size() * 3; ++i) {
		const size_t index = indices.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT
			? readAttribute<unsigned short>(model, indices, i) : readAttribute<unsigned int>(model, indices, i);

		Triangle &triangle = triangles[i / 3];
		triangle.positions[i % 3] = readAttribute<glm::vec3>(model, positions, index);
		triangle.normals[i % 3] = readAttribute<glm::vec3>(model, normals, index);
		triangle.uvs[i % 3] = readAttribute<glm::vec2>(model, uvs, index);

		// Nearly all vertices follow one joint, so use the strongest one of the first corner
		if (animated && i % 3 == 0) {
			const glm::u16vec4 joints = readAttribute<glm::u16vec4>(model, model.accessors[primitive.attributes.at("JOINTS_0")], index);
			const glm::vec4 weights = readAttribute<glm::vec4>(model, model.accessors[primitive.attributes.at("WEIGHTS_0")], index);
			int strongest = 0;
			for (int j = 1; j < 4; ++j) {
				if (weights[j] > weights[strongest])
					strongest = j;
			}
			triangle.joint = joints[strongest];
		}
	}
	return triangles;
}

void Model::initialize(const char *filename) {
	tinygltf::Model model;
	if (LoadModelFile(model, filename))
		initialize(model, 0);
}

void Model::initialize(const tinygltf::Model &model, const int meshIndex) {
	glGenVertexArrays(1, &vertexArrayID);
	glBindVertexArray(vertexArrayID);

	for (size_t i = 0; i < model.bufferViews.size(); ++i) {
		const tinygltf::BufferView &bufferView = model.bufferViews[i];

		// Skeleton and animation data, not used for drawing
		if (bufferView.target == 0)
			continue;

		const tinygltf::Buffer &buffer = model.buffers[bufferView.buffer];

		GLuint vbo;
		glGenBuffers(1, &vbo);
		glBindBuffer(bufferView.target, vbo);
		glBufferData(bufferView.target, bufferView.byteLength,
			&buffer.data.at(0) + bufferView.byteOffset, GL_STATIC_DRAW);
		bufferIDs[(int)i] = vbo;
	}

	// Each mesh used here has one primitive
	const tinygltf::Primitive &primitive = model.meshes[meshIndex].primitives[0];

	for (const auto &attrib : primitive.attributes) {
		int vaa = -1;
		if (attrib.first == "POSITION") vaa = 0;
		if (attrib.first == "NORMAL") vaa = 1;
		if (attrib.first == "TEXCOORD_0") vaa = 2;
		if (attrib.first == "JOINTS_0") vaa = 3;
		if (attrib.first == "WEIGHTS_0") vaa = 4;
		if (vaa == -1) continue;

		const tinygltf::Accessor &accessor = model.accessors[attrib.second];
		glBindBuffer(GL_ARRAY_BUFFER, bufferIDs[accessor.bufferView]);
		glEnableVertexAttribArray(vaa);
		glVertexAttribPointer(vaa, accessor.type, accessor.componentType, GL_FALSE,
			accessor.ByteStride(model.bufferViews[accessor.bufferView]), BUFFER_OFFSET(accessor.byteOffset));
	}

	const tinygltf::Accessor &indexAccessor = model.accessors[primitive.indices];
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, bufferIDs[indexAccessor.bufferView]);
	indexCount = (GLsizei)indexAccessor.count;
	indexType = indexAccessor.componentType;
	indexOffset = indexAccessor.byteOffset;
	glBindVertexArray(0);
	triangles = readTriangles(model, primitive);

	// Find longest side
	const tinygltf::Accessor &positions = model.accessors[primitive.attributes.at("POSITION")];
	length = 0.0f;
	for (int i = 0; i < 3; ++i)
		length = std::max(length, float(positions.maxValues[i] - positions.minValues[i]));

	const tinygltf::Material &material = model.materials[primitive.material];
	int colorTexture = material.pbrMetallicRoughness.baseColorTexture.index;
	int materialTexture = material.pbrMetallicRoughness.metallicRoughnessTexture.index;
	GLint materialFormat = GL_RGB;

	// Models from Sketchfab can keep their colour and specular map in this extension instead
	const auto extension = material.extensions.find("KHR_materials_pbrSpecularGlossiness");
	if (extension != material.extensions.end()) {
		colorTexture = extension->second.Get("diffuseTexture").Get("index").GetNumberAsInt();
		if (extension->second.Has("specularGlossinessTexture"))
			materialTexture = extension->second.Get("specularGlossinessTexture").Get("index").GetNumberAsInt();
		materialFormat = GL_SRGB_ALPHA;
	}

	textureID = LoadModelTexture(model, colorTexture, GL_SRGB_ALPHA);
	normalMapID = LoadModelTexture(model, material.normalTexture.index, GL_RGB);
	emissiveID = LoadModelTexture(model, material.emissiveTexture.index, GL_SRGB);
	materialMapID = LoadModelTexture(model, materialTexture, materialFormat);
}

void Model::draw() const {
	glBindVertexArray(vertexArrayID);
	glDrawElements(GL_TRIANGLES, indexCount, indexType, BUFFER_OFFSET(indexOffset));
	glBindVertexArray(0);
}

void Model::cleanup() const {
	for (const auto &buffer : bufferIDs)
		glDeleteBuffers(1, &buffer.second);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteTextures(1, &textureID);
	glDeleteTextures(1, &normalMapID);
	glDeleteTextures(1, &emissiveID);
	glDeleteTextures(1, &materialMapID);
}

#ifndef MODEL_H
#define MODEL_H

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <tiny_gltf.h>

#include <map>
#include <vector>

bool LoadModelFile(tinygltf::Model &model, const char *filename);

// Copy of the mesh for ray tracing
struct Triangle {
	glm::vec3 positions[3];
	glm::vec3 normals[3];
	glm::vec2 uvs[3];

	// Moves the triangle the most, for animated models
	int joint;
};

// One mesh of a GLTF file, with its textures
struct Model {
	GLuint vertexArrayID;
	std::map<int, GLuint> bufferIDs;
	GLuint textureID;
	GLuint normalMapID;
	GLuint emissiveID;

	// Roughness and metal, or specular colour and glossiness, depending on the file
	GLuint materialMapID;

	GLsizei indexCount;
	GLenum indexType;
	size_t indexOffset;

	std::vector<Triangle> triangles;

	// Longest side, used for scaling
	float length;

	void initialize(const char *filename);
	void initialize(const tinygltf::Model &model, int meshIndex);
	void draw() const;
	void cleanup() const;
};

#endif //MODEL_H

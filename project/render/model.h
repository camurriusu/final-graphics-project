#ifndef MODEL_H
#define MODEL_H

#include <glad/gl.h>
#include <tiny_gltf.h>

#include <map>

bool LoadModelFile(tinygltf::Model &model, const char *filename);

// One mesh of a GLTF file, with its textures
struct Model {
	GLuint vertexArrayID;
	std::map<int, GLuint> bufferIDs;
	GLuint textureID;
	GLuint normalMapID;
	GLuint emissiveID;

	GLsizei indexCount;
	GLenum indexType;
	size_t indexOffset;

	// Longest side, used for scaling
	float length;

	void initialize(const char *filename);
	void initialize(const tinygltf::Model &model, int meshIndex);
	void draw() const;
	void cleanup() const;
};

#endif //MODEL_H

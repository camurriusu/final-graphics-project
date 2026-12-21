#ifndef MODEL_H
#define MODEL_H

#include <glad/gl.h>

#include <map>

// First mesh of a GLTF file, with its colour texture and normal map
struct Model {
	GLuint vertexArrayID;
	std::map<int, GLuint> bufferIDs;
	GLuint textureID;
	GLuint normalMapID;

	GLsizei indexCount;
	GLenum indexType;

	// Longest side, used for scaling
	float length;

	void initialize(const char *filename);
	void draw() const;
	void cleanup() const;
};

#endif //MODEL_H

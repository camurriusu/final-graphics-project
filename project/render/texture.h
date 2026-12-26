#ifndef TEXTURE_H
#define TEXTURE_H

#include <glad/gl.h>

// Image file and the shader variable it is read from
struct TextureFile {
	const char *samplerName;
	const char *path;

	// GL_SRGB for colours, GL_RGB for normal maps, GL_RED for height and roughness maps
	GLint format;

	// Convert DirectX normal map to OpenGL
	bool flipGreen = false;
};

GLuint CreateTextureTileBox(const unsigned char *img, int w, int h, GLint format, GLenum imageFormat);
void LoadTextures(GLuint programID, const TextureFile files[], int count, GLuint textureIDs[]);
void BindTextures(const GLuint textureIDs[], int count);
GLuint CreateScreenTexture(int w, int h, GLint format);

#endif //TEXTURE_H

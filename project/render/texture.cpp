#include "texture.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#include <iostream>

// Repeating texture with mipmaps
GLuint CreateTextureTileBox(const unsigned char *img, const int w, const int h, const GLint format, const GLenum imageFormat) {
	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, imageFormat, GL_UNSIGNED_BYTE, img);
	glGenerateMipmap(GL_TEXTURE_2D);

	return texture;
}

static GLuint LoadTextureTileBox(const TextureFile &file) {
	int w, h, channels;
	unsigned char *img = stbi_load(file.path, &w, &h, &channels, 3);
	if (!img) {
		std::cout << "Failed to load texture " << file.path << std::endl;
		return 0;
	}

	if (file.flipGreen) {
		for (int i = 0; i < w * h; ++i)
			img[i * 3 + 1] = 255 - img[i * 3 + 1];
	}

	const GLuint texture = CreateTextureTileBox(img, w, h, file.format, GL_RGB);
	stbi_image_free(img);
	return texture;
}

// Load textures and connect each to its shader variable, using texture units from 0
void LoadTextures(const GLuint programID, const TextureFile files[], const int count, GLuint textureIDs[]) {
	glUseProgram(programID);
	for (int i = 0; i < count; ++i) {
		textureIDs[i] = LoadTextureTileBox(files[i]);
		glUniform1i(glGetUniformLocation(programID, files[i].samplerName), i);
	}
}

void BindTextures(const GLuint textureIDs[], const int count) {
	for (int i = 0; i < count; ++i) {
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, textureIDs[i]);
	}
}

// Empty texture to draw into
GLuint CreateScreenTexture(const int w, const int h, const GLint format) {
	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	return texture;
}

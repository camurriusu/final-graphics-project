#include "ice.h"
#include "settings.h"
#include <render/shader.h>
#include <render/texture.h>

#include <iostream>

static const TextureFile TEXTURE_FILES[ICE_TEXTURES] = {
	{"iceTexture", "../project/textures/ground_0031_2k_8WrVeG/ground_0031_color_2k.jpg", GL_SRGB},
	{"frostTexture", "../project/textures/Snow-Capped+Ice+2K_060525/Snow-Capped Ice 2K_BaseColor.png", GL_SRGB},
	{"iceNormalMap", "../project/textures/ground_0031_2k_8WrVeG/ground_0031_normal_opengl_2k.png", GL_RGB},
	{"frostNormalMap", "../project/textures/Snow-Capped+Ice+2K_060525/Snow-Capped Ice 2K_Normal.png", GL_RGB, true},
	{"iceRoughnessMap", "../project/textures/ground_0031_2k_8WrVeG/ground_0031_roughness_2k.jpg", GL_RED},
	{"frostRoughnessMap", "../project/textures/Snow-Capped+Ice+2K_060525/Snow-Capped Ice 2K_Roughness.png", GL_RED},
};

void Ice::initialize() {
	// One square the size of a terrain chunk
	constexpr GLfloat vertex_buffer_data[12] = {
		0.0f, 0.0f, CHUNK_SIZE,
		CHUNK_SIZE, 0.0f, CHUNK_SIZE,
		CHUNK_SIZE, 0.0f, 0.0f,
		0.0f, 0.0f, 0.0f,
	};

	constexpr GLuint index_buffer_data[6] = {
		0, 1, 2,
		0, 2, 3
	};

	glGenVertexArrays(1, &vertexArrayID);
	glBindVertexArray(vertexArrayID);

	glGenBuffers(1, &vertexBufferID);
	glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertex_buffer_data), vertex_buffer_data, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

	glGenBuffers(1, &indexBufferID);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(index_buffer_data), index_buffer_data, GL_STATIC_DRAW);
	glBindVertexArray(0);

	programID = LoadShadersFromFile("../project/shader/ice.vert", "../project/shader/ice.frag", "../project/shader/common.frag", "../project/shader/trace.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;
	mvpMatrixID = glGetUniformLocation(programID, "MVP");
	modelOffsetID = glGetUniformLocation(programID, "modelOffset");

	depthProgramID = LoadShadersFromFile("../project/shader/ice.vert", "../project/shader/depth.frag");
	if (depthProgramID == 0) std::cerr << "Failed to load depth shaders." << std::endl;
	depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");
	depthModelOffsetID = glGetUniformLocation(depthProgramID, "modelOffset");

	LoadTextures(programID, TEXTURE_FILES, ICE_TEXTURES, textureIDs);
}

// Depth only, for soft shadows
void Ice::renderDepth(const glm::mat4 &cameraMatrix, const Lighting &lighting, const Terrain &terrain) const {
	glUseProgram(depthProgramID);
	glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &cameraMatrix[0][0]);
	drawSquares(depthModelOffsetID, lighting, terrain);
}

void Ice::render(const glm::mat4 &cameraMatrix, const Lighting &lighting, const Terrain &terrain, const RayTracer &rayTracer) const {
	glUseProgram(programID);

	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &cameraMatrix[0][0]);
	lighting.setUniforms(programID);
	BindTextures(textureIDs, ICE_TEXTURES);
	rayTracer.setUniforms(programID, terrain);
	SetUniform(programID, "rayTracing", settings.tracedReflections);
	SetUniform(programID, "iceTileSize", settings.iceTileSize);
	SetUniform(programID, "iceBrightness", settings.iceBrightness);
	SetUniform(programID, "frostBrightness", settings.frostBrightness);
	SetUniform(programID, "frostPatchSize", settings.frostPatchSize);
	SetUniform(programID, "iceBumps", settings.iceBumps);
	SetUniform(programID, "frostBumps", settings.frostBumps);
	SetUniform(programID, "minReflection", settings.iceReflection);

	// Ice has its own setting, instead of the one from lighting
	SetUniform(programID, "specularIntensity", settings.iceSpecularIntensity);

	drawSquares(modelOffsetID, lighting, terrain);
}

// Draw ice under every loaded terrain chunk, so it never goes past the terrain
void Ice::drawSquares(const GLuint offsetID, const Lighting &lighting, const Terrain &terrain) const {
	glBindVertexArray(vertexArrayID);
	for (const auto &chunk : terrain.chunks) {
		if (chunk.second.lowest.y >= settings.iceHeight || isBoxInFog(lighting.cameraPosition, chunk.second.lowest, chunk.second.highest))
			continue;

		const glm::vec3 modelOffset(chunk.first.first * CHUNK_SIZE, settings.iceHeight, chunk.first.second * CHUNK_SIZE);
		glUniform3fv(offsetID, 1, &modelOffset[0]);
		glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, (void*)0);
	}
	glBindVertexArray(0);
}

void Ice::cleanup() const {
	glDeleteBuffers(1, &vertexBufferID);
	glDeleteBuffers(1, &indexBufferID);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteTextures(ICE_TEXTURES, textureIDs);
	glDeleteProgram(programID);
	glDeleteProgram(depthProgramID);
}

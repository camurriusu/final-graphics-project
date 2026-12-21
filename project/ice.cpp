#include "ice.h"
#include "terrain.h"
#include <render/shader.h>

#include <iostream>

void Ice::initialize(const GLuint textures[5]) {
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

	programID = LoadShadersFromFile("../project/shader/ice.vert", "../project/shader/ice.frag");
	if (programID == 0) std::cerr << "Failed to load shaders." << std::endl;

	mvpMatrixID = glGetUniformLocation(programID, "MVP");
	modelOffsetID = glGetUniformLocation(programID, "modelOffset");
	cameraPositionID = glGetUniformLocation(programID, "cameraPosition");
	sunDirectionID = glGetUniformLocation(programID, "sunDirection");
	sunIntensityID = glGetUniformLocation(programID, "sunIntensity");
	lightMatrixID = glGetUniformLocation(programID, "lightSpaceMatrices");
	shadowMapIDs[0] = glGetUniformLocation(programID, "shadowMaps[0]");
	shadowMapIDs[1] = glGetUniformLocation(programID, "shadowMaps[1]");
	fogDistanceID = glGetUniformLocation(programID, "fogDistance");
	fogFadeID = glGetUniformLocation(programID, "fogFade");

	const char *samplerNames[5] = {"iceTexture", "frostTexture", "iceNormalMap", "frostNormalMap", "skyTexture"};
	for (int i = 0; i < 5; ++i) {
		samplerIDs[i] = glGetUniformLocation(programID, samplerNames[i]);
		textureIDs[i] = textures[i];
	}
}

void Ice::render(const glm::mat4 &cameraMatrix, const glm::vec3 &cameraPosition, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 lightMatrices[SHADOW_CASCADES], const GLuint shadowMaps[SHADOW_CASCADES], const Terrain &terrain) const {
	glUseProgram(programID);

	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &cameraMatrix[0][0]);
	glUniform3fv(cameraPositionID, 1, &cameraPosition[0]);
	glUniform3fv(sunDirectionID, 1, &sunDirection[0]);
	glUniform3fv(sunIntensityID, 1, &sunIntensity[0]);

	glUniformMatrix4fv(lightMatrixID, SHADOW_CASCADES, GL_FALSE, &lightMatrices[0][0][0]);
	for (int i = 0; i < SHADOW_CASCADES; ++i) {
		glActiveTexture(GL_TEXTURE5 + i);
		glBindTexture(GL_TEXTURE_2D, shadowMaps[i]);
		glUniform1i(shadowMapIDs[i], 5 + i);
	}
	glUniform1f(fogDistanceID, VIEW_DISTANCE);
	glUniform1f(fogFadeID, FOG_FADE);

	for (int i = 0; i < 5; ++i) {
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, textureIDs[i]);
		glUniform1i(samplerIDs[i], i);
	}

	// Draw ice under every loaded terrain chunk, so it never goes past the terrain
	glBindVertexArray(vertexArrayID);
	for (const auto &chunk : terrain.chunks) {
		if (!chunk.second.hasIce)
			continue;

		const glm::vec3 modelOffset(chunk.first.first * CHUNK_SIZE, ICE_HEIGHT, chunk.first.second * CHUNK_SIZE);
		glUniform3fv(modelOffsetID, 1, &modelOffset[0]);
		glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, (void*)0);
	}
	glBindVertexArray(0);
}

void Ice::cleanup() const {
	glDeleteBuffers(1, &vertexBufferID);
	glDeleteBuffers(1, &indexBufferID);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteProgram(programID);
}

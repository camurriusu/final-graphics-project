#include "ice.h"
#include "terrain.h"
#include <render/shader.h>

#include <iostream>

// Stay within loaded terrain
static constexpr float HALF_SIZE = VIEW_CHUNKS * CHUNK_SIZE;

void Ice::initialize(const GLuint textures[5]) {
	constexpr GLfloat vertex_buffer_data[12] = {
		-HALF_SIZE, 0.0f, HALF_SIZE,
		HALF_SIZE, 0.0f, HALF_SIZE,
		HALF_SIZE, 0.0f, -HALF_SIZE,
		-HALF_SIZE, 0.0f, -HALF_SIZE,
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
	lightMatrixID = glGetUniformLocation(programID, "lightSpaceMatrix");
	shadowMapID = glGetUniformLocation(programID, "shadowMap");

	const char *samplerNames[5] = {"iceTexture", "frostTexture", "iceNormalMap", "frostNormalMap", "skyTexture"};
	for (int i = 0; i < 5; ++i) {
		samplerIDs[i] = glGetUniformLocation(programID, samplerNames[i]);
		textureIDs[i] = textures[i];
	}
}

void Ice::render(const glm::mat4 &cameraMatrix, const glm::vec3 &cameraPosition, const glm::vec3 &sunDirection, const glm::vec3 &sunIntensity, const glm::mat4 &lightMatrix, const GLuint shadowMap) const {
	glUseProgram(programID);

	// Follow camera so ice never ends
	const glm::vec3 modelOffset(cameraPosition.x, ICE_HEIGHT, cameraPosition.z);

	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &cameraMatrix[0][0]);
	glUniform3fv(modelOffsetID, 1, &modelOffset[0]);
	glUniform3fv(cameraPositionID, 1, &cameraPosition[0]);
	glUniform3fv(sunDirectionID, 1, &sunDirection[0]);
	glUniform3fv(sunIntensityID, 1, &sunIntensity[0]);

	glUniformMatrix4fv(lightMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);
	glActiveTexture(GL_TEXTURE5);
	glBindTexture(GL_TEXTURE_2D, shadowMap);
	glUniform1i(shadowMapID, 5);

	for (int i = 0; i < 5; ++i) {
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, textureIDs[i]);
		glUniform1i(samplerIDs[i], i);
	}

	glBindVertexArray(vertexArrayID);
	glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, (void*)0);
	glBindVertexArray(0);
}

void Ice::cleanup() const {
	glDeleteBuffers(1, &vertexBufferID);
	glDeleteBuffers(1, &indexBufferID);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteProgram(programID);
}

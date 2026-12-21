#include "skybox.h"
#include <render/shader.h>
#include <stb/stb_image.h>

#include <iostream>

static GLuint LoadSkyboxTexture(const char *path, int& w, int& h) {
	w = h = 0;
	int channels;
	uint8_t* img = stbi_load(path, &w, &h, &channels, 3);
	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	if (img) {
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB,
			w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, img);
	} else {
		std::cout << "Failed to load texture " << path << std::endl;
	}
	stbi_image_free(img);

	return texture;
}

// Vertex definition for a canonical box
constexpr GLfloat vertex_buffer_data[72] = {
	-1.0f, -1.0f, 1.0f,
	1.0f, -1.0f, 1.0f,
	1.0f, 1.0f, 1.0f,
	-1.0f, 1.0f, 1.0f,

	1.0f, -1.0f, -1.0f,
	-1.0f, -1.0f, -1.0f,
	-1.0f, 1.0f, -1.0f,
	1.0f, 1.0f, -1.0f,
 
	-1.0f, -1.0f, -1.0f,
	-1.0f, -1.0f, 1.0f,
	-1.0f, 1.0f, 1.0f,
	-1.0f, 1.0f, -1.0f,

	1.0f, -1.0f, 1.0f,
	1.0f, -1.0f, -1.0f,
	1.0f, 1.0f, -1.0f,
	1.0f, 1.0f, 1.0f,

	-1.0f, 1.0f, 1.0f,
	1.0f, 1.0f, 1.0f,
	1.0f, 1.0f, -1.0f,
	-1.0f, 1.0f, -1.0f,

	-1.0f, -1.0f, -1.0f,
	1.0f, -1.0f, -1.0f,
	1.0f, -1.0f, 1.0f,
	-1.0f, -1.0f, 1.0f,
};

// Reverse triangles so all sides aren't culled
const GLuint index_buffer_data[36] = {
	0, 2, 1,
	0, 3, 2,

	4, 6, 5,
	4, 7, 6,

	8, 10, 9,
	8, 11, 10,

	12, 14, 13,
	12, 15, 14,

	16, 18, 17,
	16, 19, 18,

	20, 22, 21,
	20, 23, 22,
};

constexpr GLfloat default_uv_buffer_data[48] = {
	0.50f, 2.0f/3.0f,
	0.25f, 2.0f/3.0f,
	0.25f, 1.0f/3.0f,
	0.50f, 1.0f/3.0f,

	1.00f, 2.0f/3.0f,
	0.75f, 2.0f/3.0f,
	0.75f, 1.0f/3.0f,
	1.00f, 1.0f/3.0f,

	0.75f, 2.0f/3.0f,
	0.50f, 2.0f/3.0f,
	0.50f, 1.0f/3.0f,
	0.75f, 1.0f/3.0f,

	0.25f, 2.0f/3.0f,
	0.00f, 2.0f/3.0f,
	0.00f, 1.0f/3.0f,
	0.25f, 1.0f/3.0f,

	0.50f, 1.0f/3.0f,
	0.25f, 1.0f/3.0f,
	0.25f, 0.0f,
	0.50f, 0.0f,

	0.50f, 1.0f,
	0.25f, 1.0f,
	0.25f, 2.0f/3.0f,
	0.50f, 2.0f/3.0f,
};

void Skybox::initialize() {
	// Create a vertex array object
	glGenVertexArrays(1, &vertexArrayID);
	glBindVertexArray(vertexArrayID);

	// Create a vertex buffer object to store the vertex data
	glGenBuffers(1, &vertexBufferID);
	glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertex_buffer_data), vertex_buffer_data, GL_STATIC_DRAW);

	// Load a texture (before the UVs, which need its size)
	// --------------------
	int textureWidth, textureHeight;
	textureID = LoadSkyboxTexture("../project/textures/sky.png", textureWidth, textureHeight);
	// --------------------

	// Create a vertex buffer object to store the UV data
	// --------------------------------------------------------

	// remove black lines by shifting UV by half a texel
	GLfloat uv_buffer_data[48];
	for (int k = 0; k < 48; ++k) uv_buffer_data[k] = default_uv_buffer_data[k];

	const float du = textureWidth  > 0 ? 0.5f / static_cast<float>(textureWidth)  : 0.0f;
	const float dv = textureHeight > 0 ? 0.5f / static_cast<float>(textureHeight) : 0.0f;

	for (int face = 0; face < 6; ++face) {
		// get UV centre of current face
		float centreU = 0.0f;
		float centreV = 0.0f;

		for (int i = 0; i < 4; ++i) {
			centreU += uv_buffer_data[face*8 + 2*i];
			centreV += uv_buffer_data[face*8 + 2*i + 1];
		}

		centreU /= 4.0f;
		centreV /= 4.0f;

		// apply half texel shift
		for (int i = 0; i < 4; ++i) {
			float& u = uv_buffer_data[face*8 + 2*i];
			float& v = uv_buffer_data[face*8 + 2*i + 1];

			u += u < centreU ? du : -du;
			v += v < centreV ? dv : -dv;
		}
	}

	glGenBuffers(1, &uvBufferID);
	glBindBuffer(GL_ARRAY_BUFFER, uvBufferID);
	glBufferData(GL_ARRAY_BUFFER, sizeof(uv_buffer_data), uv_buffer_data, GL_STATIC_DRAW);
	// --------------------------------------------------------

	// Create an index buffer object to store the index data that defines triangle faces
	glGenBuffers(1, &indexBufferID);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(index_buffer_data), index_buffer_data, GL_STATIC_DRAW);

	// Create and compile our GLSL program from the shaders
	programID = LoadShadersFromFile("../project/shader/sky.vert", "../project/shader/sky.frag");
	if (programID == 0)
	{
		std::cerr << "Failed to load shaders." << std::endl;
	}

	// Get a handle for our "MVP" uniform
	mvpMatrixID = glGetUniformLocation(programID, "MVP");

	// Get a handle to texture sampler
	// -------------------------------------
	textureSamplerID = glGetUniformLocation(programID, "textureSampler");
	sunDirectionID = glGetUniformLocation(programID, "sunDirection");
	// -------------------------------------
}

void Skybox::render(const glm::mat4 &cameraMatrix, const glm::vec3 &sunDirection) const {
	glBindVertexArray(vertexArrayID);

	glUseProgram(programID);

	glEnableVertexAttribArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);

	glm::mat4 mvp = cameraMatrix;
	glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
	glUniform3fv(sunDirectionID, 1, &sunDirection[0]);

	// Enable UV buffer and texture sampler
	// ------------------------------------------
	glEnableVertexAttribArray(1);
	glBindBuffer(GL_ARRAY_BUFFER, uvBufferID);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, 0);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, textureID);
	glUniform1i(textureSamplerID, 0);
	// ------------------------------------------

	// Draw the skybox
	glDrawElements(
		GL_TRIANGLES,      // mode
		36,    			   // number of indices
		GL_UNSIGNED_INT,   // type
		(void*)0           // element array buffer offset
	);

	glDisableVertexAttribArray(0);
	glDisableVertexAttribArray(1);
	glDisableVertexAttribArray(2);
}

void Skybox::cleanup() const {
	glDeleteBuffers(1, &vertexBufferID);
	glDeleteBuffers(1, &indexBufferID);
	glDeleteVertexArrays(1, &vertexArrayID);
	glDeleteBuffers(1, &uvBufferID);
	glDeleteTextures(1, &textureID);
	glDeleteProgram(programID);
}

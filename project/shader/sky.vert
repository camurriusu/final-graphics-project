#version 330 core

// Input
layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec2 vertexUV;

// Output data, to be interpolated for each fragment
out vec2 uv;
out vec3 direction;

// Matrix for vertex transformation
uniform mat4 MVP;

void main() {
	// Transform vertex
	gl_Position = MVP * vec4(vertexPosition, 1);

	gl_Position.z = 0.0;

	// Pass UV to the fragment shader
	uv = vertexUV;

	// Direction from camera, for below the horizon
	direction = vertexPosition;
}

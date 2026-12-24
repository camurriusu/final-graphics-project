#version 330 core

// Input
layout(location = 0) in vec2 vertexPosition;
layout(location = 1) in vec2 vertexUV;
layout(location = 2) in vec4 vertexColor;

// Output data, to be interpolated for each fragment
out vec2 uv;
out vec4 color;

uniform vec2 screenSize;

void main() {
	uv = vertexUV;
	color = vertexColor;

	// Pixels from the top left corner to -1 to 1 from the bottom left
	vec2 position = vertexPosition / screenSize * 2.0 - 1.0;
	gl_Position = vec4(position.x, -position.y, 0.0, 1.0);
}

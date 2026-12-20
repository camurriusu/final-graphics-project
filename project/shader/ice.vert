#version 330 core

// Input
layout(location = 0) in vec3 vertexPosition;

// Output data, to be interpolated for each fragment
out vec3 worldPosition;

uniform mat4 MVP;
uniform vec3 modelOffset;

void main() {
    // World-space geometry
    worldPosition = vertexPosition + modelOffset;

    // Transform vertex
    gl_Position = MVP * vec4(worldPosition, 1);
}

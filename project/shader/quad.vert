#version 330 core

// Output data, to be interpolated for each fragment
out vec2 uv;

void main() {
    // One triangle covering the whole screen, from the vertex number alone
    vec2 position = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    uv = position;
    gl_Position = vec4(position * 2.0 - 1.0, 0.0, 1.0);
}

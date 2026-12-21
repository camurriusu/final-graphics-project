#version 330 core

// Put before the SSAO shaders by LoadShadersFromFile

uniform sampler2D depthTexture;
uniform mat4 projection;

// Distance in front of the camera, by undoing the projection of depth
float viewDistance(vec2 uv) {
	// Exact depth pixel, the offset keeps rounding off the border between two pixels
	ivec2 size = textureSize(depthTexture, 0);
	ivec2 pixel = clamp(ivec2(uv * vec2(size) + 0.25), ivec2(0), size - 1);
	float depth = texelFetch(depthTexture, pixel, 0).r * 2.0 - 1.0;
	return projection[3][2] / (depth + projection[2][2]);
}

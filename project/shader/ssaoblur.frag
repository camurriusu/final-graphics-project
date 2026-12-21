#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D ssaoTexture;
uniform sampler2D depthTexture;
uniform mat4 inverseProjection;

// Neighbours further than this from the surface's expected value, relative to it, are on another surface
const float DEPTH_TOLERANCE = 0.1;

// 1 / distance from the camera, rebuilt from depth; it changes in a straight line across the screen for any flat surface
float inverseDepth(vec2 coord) {
	// Read an exact depth pixel, a quarter pixel off the border between two, so rounding cannot pick either
	ivec2 pixel = ivec2(coord * vec2(textureSize(depthTexture, 0)) + 0.25);
	float depth = texelFetch(depthTexture, pixel, 0).r;
	vec4 position = inverseProjection * vec4(coord * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
	return -position.w / position.z;
}

void main()
{
	// Average 4 x 4 pixels, which covers each angle of the 4 x 4 pattern exactly once,
	// but only those on the same surface, so occlusion does not leak across edges
	vec2 texel = 1.0 / vec2(textureSize(ssaoTexture, 0));
	float centre = inverseDepth(uv);

	// Slope across the screen, from the closer neighbour on each side
	vec2 depthTexel = 1.0 / vec2(textureSize(depthTexture, 0));
	float left = inverseDepth(uv - vec2(depthTexel.x, 0.0)) - centre;
	float right = inverseDepth(uv + vec2(depthTexel.x, 0.0)) - centre;
	float down = inverseDepth(uv - vec2(0.0, depthTexel.y)) - centre;
	float up = inverseDepth(uv + vec2(0.0, depthTexel.y)) - centre;
	vec2 slope = vec2(abs(right) < abs(left) ? right : -left, abs(up) < abs(down) ? up : -down) / depthTexel;

	float sum = 0.0;
	float count = 0.0;
	for (int x = -2; x < 2; ++x) {
		for (int y = -2; y < 2; ++y) {
			vec2 coord = uv + vec2(x, y) * texel;
			float expected = centre + dot(slope, coord - uv);
			if (abs(inverseDepth(coord) - expected) < DEPTH_TOLERANCE * centre) {
				sum += texture(ssaoTexture, coord).r;
				count += 1.0;
			}
		}
	}
	finalColor = vec3(count > 0.0 ? sum / count : 1.0);
}

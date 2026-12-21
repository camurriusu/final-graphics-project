in vec2 uv;

out float finalOcclusion;

uniform sampler2D ssaoTexture;

// Neighbours with a bigger relative difference are on another surface
const float DEPTH_TOLERANCE = 0.1;

// Changes linearly across the screen on flat surfaces, unlike distance
float inverseDistance(vec2 coord) {
	return 1.0 / viewDistance(coord);
}

void main() {
	float centre = inverseDistance(uv);

	// Slope across the screen, from the closer neighbour on each side
	vec2 depthTexel = 1.0 / vec2(textureSize(depthTexture, 0));
	float left = centre - inverseDistance(uv - vec2(depthTexel.x, 0.0));
	float right = inverseDistance(uv + vec2(depthTexel.x, 0.0)) - centre;
	float down = centre - inverseDistance(uv - vec2(0.0, depthTexel.y));
	float up = inverseDistance(uv + vec2(0.0, depthTexel.y)) - centre;
	vec2 slope = vec2(abs(right) < abs(left) ? right : left, abs(up) < abs(down) ? up : down) / depthTexel;

	// Average the 4 x 4 pattern, but only pixels on the same surface
	vec2 texel = 1.0 / vec2(textureSize(ssaoTexture, 0));
	float sum = 0.0;
	float count = 0.0;
	for (int x = -2; x < 2; ++x) {
		for (int y = -2; y < 2; ++y) {
			vec2 offset = vec2(x, y) * texel;
			float expected = centre + dot(slope, offset);
			if (abs(inverseDistance(uv + offset) - expected) < DEPTH_TOLERANCE * centre) {
				sum += texture(ssaoTexture, uv + offset).r;
				count += 1.0;
			}
		}
	}
	finalOcclusion = count > 0.0 ? sum / count : 1.0;
}

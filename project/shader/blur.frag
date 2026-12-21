#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D blurTexture;
uniform vec2 direction;

// Binomial weights, close to a Gaussian: 1 8 28 56 70 56 28 8 1, divided by 256
const float weights[5] = float[](70.0, 56.0, 28.0, 8.0, 1.0);

void main() {
	// Blur along one direction, in steps of one texel
	vec2 step = direction / vec2(textureSize(blurTexture, 0));
	vec3 sum = texture(blurTexture, uv).rgb * weights[0];
	for (int i = 1; i < 5; ++i) {
		sum += texture(blurTexture, uv + step * float(i)).rgb * weights[i];
		sum += texture(blurTexture, uv - step * float(i)).rgb * weights[i];
	}
	finalColor = sum / 256.0;
}

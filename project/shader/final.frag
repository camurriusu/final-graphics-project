#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D sceneTexture;
uniform sampler2D bloomTexture;
uniform sampler2D ssaoTexture;

// Zero when turned off
uniform float ssaoAmount;
uniform float bloomStrength;
uniform float exposure;
uniform float gamma;

void main() {
	// Scene darkened where surfaces meet, plus glow
	float light = mix(1.0, texture(ssaoTexture, uv).r, ssaoAmount);
	vec3 v = texture(sceneTexture, uv).rgb * light + texture(bloomTexture, uv).rgb * bloomStrength;
	v *= exposure;

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/gamma));
}

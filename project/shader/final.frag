#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D sceneTexture;
uniform sampler2D bloomTexture;
uniform sampler2D ssaoTexture;

const float BLOOM_STRENGTH = 1.6;

void main()
{
	// Scene darkened where surfaces meet, plus glow
	vec3 v = texture(sceneTexture, uv).rgb * texture(ssaoTexture, uv).r + texture(bloomTexture, uv).rgb * BLOOM_STRENGTH;

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/2.2));
}

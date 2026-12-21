#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D sceneTexture;
uniform sampler2D bloomTexture;
uniform float strength;

void main()
{
	// Scene plus glow
	vec3 v = texture(sceneTexture, uv).rgb + texture(bloomTexture, uv).rgb * strength;

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/2.2));
}

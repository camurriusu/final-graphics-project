#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D sceneTexture;
uniform float threshold;

void main()
{
	// Keep only the brightness above the threshold
	vec3 c = texture(sceneTexture, uv).rgb;
	finalColor = max(c - vec3(threshold), 0.0);
}

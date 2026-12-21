#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D sceneTexture;

// Only parts brighter than this glow
const float THRESHOLD = 2.0;

void main()
{
	// Keep only the brightness above the threshold
	vec3 c = texture(sceneTexture, uv).rgb;
	finalColor = max(c - THRESHOLD, 0.0);
}

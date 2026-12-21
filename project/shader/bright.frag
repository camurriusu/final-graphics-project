#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D sceneTexture;

// Only parts brighter than this glow
const float THRESHOLD = 2.0;

void main() {
	vec3 color = texture(sceneTexture, uv).rgb;
	float brightness = dot(color, vec3(0.2126, 0.7152, 0.0722));

	// Scale all channels together, so the glow keeps its colour
	finalColor = color * max(brightness - THRESHOLD, 0.0) / max(brightness, THRESHOLD);
}

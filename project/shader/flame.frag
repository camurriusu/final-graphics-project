#version 330 core

in vec2 uv;

out vec4 finalColor;

uniform sampler2D textureSampler;
uniform sampler2D emissiveTexture;
uniform float brightness;

void main() {
	// Alpha gives the shape of the flame, added to the colour behind it
	float shape = texture(textureSampler, uv).a;
	finalColor = vec4(texture(emissiveTexture, uv).rgb * shape * brightness, 1.0);
}

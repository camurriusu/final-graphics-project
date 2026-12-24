#version 330 core

in vec2 uv;
in vec4 color;

out vec4 finalColor;

uniform sampler2D fontTexture;

void main() {
	// White letters on black, so any channel says how solid it is
	finalColor = vec4(color.rgb, color.a * texture(fontTexture, uv).r);
}

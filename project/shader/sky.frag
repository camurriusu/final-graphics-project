// Add UV input to this fragment shader
in vec2 uv;
in vec3 direction;

out vec3 finalColor;

void main()
{
	// Texture lookup
	vec3 color = toHDR(texture(skyTexture, uv).rgb);

	// Below the horizon, show the same colours as the fog
	vec3 d = normalize(direction);
	finalColor = mix(horizonFogColor(d.xz), color, smoothstep(-0.02, 0.0, d.y));
}

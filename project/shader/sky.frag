#version 330 core

// Add UV input to this fragment shader
in vec2 uv;
in vec3 direction;

// Add the texture sampler
uniform sampler2D textureSampler;
uniform vec3 sunDirection;

// Must match fog in other shaders
const float FOG_COLOR_HEIGHT = 0.1;

out vec3 finalColor;

// Find sky colour in a direction, using same layout as skybox
vec3 skyColor(vec3 d) {
	vec3 a = abs(d);
	float longest = max(a.x, max(a.y, a.z));

	// Stay inside each face
	d = d / longest * 0.999;

	vec2 uv;
	if (longest == a.y)
		uv = vec2(0.375 - d.x / 8.0, d.y > 0.0 ? (1.0 + d.z) / 6.0 : (5.0 - d.z) / 6.0);
	else if (longest == a.z)
		uv = vec2(d.z > 0.0 ? 0.375 - d.x / 8.0 : 0.875 + d.x / 8.0, 0.5 - d.y / 6.0);
	else
		uv = vec2(d.x > 0.0 ? 0.125 + d.z / 8.0 : 0.625 - d.z / 8.0, 0.5 - d.y / 6.0);

	// Undo gamma and tone mapping, like the other shaders
	vec3 c = pow(textureLod(textureSampler, uv, 0.0).rgb, vec3(2.2));
	return c / max(1.0 - c, 0.05);
}

// Fog colour from the sky just above the horizon in 4 directions: towards the sun, away, and both sides
vec3 horizonFogColor(vec2 direction) {
	vec2 sunSide = normalize(sunDirection.xz);
	vec2 side = vec2(-sunSide.y, sunSide.x);
	vec3 towards = skyColor(normalize(vec3(sunSide.x, FOG_COLOR_HEIGHT, sunSide.y)));
	vec3 away = skyColor(normalize(vec3(-sunSide.x, FOG_COLOR_HEIGHT, -sunSide.y)));
	vec3 left = skyColor(normalize(vec3(side.x, FOG_COLOR_HEIGHT, side.y)));
	vec3 right = skyColor(normalize(vec3(-side.x, FOG_COLOR_HEIGHT, -side.y)));

	// Squared cosines of the angles add up to 1, so the blend stays smooth
	direction = normalize(direction);
	float a = dot(direction, sunSide);
	float b = dot(direction, side);
	return towards * pow(max(a, 0.0), 2.0) + away * pow(max(-a, 0.0), 2.0)
		+ left * pow(max(b, 0.0), 2.0) + right * pow(max(-b, 0.0), 2.0);
}

void main()
{
    // Texture lookup
    finalColor = texture(textureSampler, uv).rgb;

    // Below the horizon, show the same colours as the fog
    vec3 d = normalize(direction);
    vec3 fogColor = horizonFogColor(d.xz);

    // Tone mapping and gamma correction, like the other shaders
    fogColor = pow(fogColor / (1.0 + fogColor), vec3(1.0/2.2));
    finalColor = mix(finalColor, fogColor, 1.0 - smoothstep(-0.02, 0.0, d.y));
}

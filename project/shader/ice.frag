#version 330 core

in vec3 worldPosition;

out vec3 finalColor;

uniform vec3 cameraPosition;
uniform vec3 sunDirection;
uniform vec3 sunIntensity;

uniform sampler2D iceTexture;
uniform sampler2D iceNormalMap;
uniform sampler2D skyTexture;

const float PI = 3.14159265359;
const float TILE_SIZE = 24.0;
const float ICE_BRIGHTNESS = 0.4;
const float BUMP_STRENGTH = 0.05;
const float MIN_REFLECTION = 0.3;
const float SHININESS = 1400.0;
const float HIGHLIGHT_STRENGTH = 4.0;
const vec3 ambient = vec3(0.3, 0.35, 0.45);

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

	// Undo gamma and tone mapping
	vec3 c = pow(textureLod(skyTexture, uv, 0.0).rgb, vec3(2.2));
	return c / max(1.0 - c, 0.05);
}

void main()
{
	// Mix two sizes of texture to hide repetition
	vec2 uv = worldPosition.xz / TILE_SIZE;
	vec3 color = mix(texture(iceTexture, uv).rgb, texture(iceTexture, uv * 0.23).rgb, 0.5) * ICE_BRIGHTNESS;

	// Normal mapping
	vec2 tilt = texture(iceNormalMap, uv).rg * 2.0 - 1.0;
	vec3 n = normalize(vec3(tilt.x * BUMP_STRENGTH, 1.0, -tilt.y * BUMP_STRENGTH));

	// Lighting
	vec3 l = normalize(sunDirection);
	float cosineRule = max(dot(n,l), 0.0);
	vec3 v = color * (ambient + cosineRule * sunIntensity / PI);

	// Reflect more sky at shallow angles
	vec3 e = normalize(cameraPosition - worldPosition);
	vec3 r = reflect(-e, n);
	r.y = abs(r.y);
	float fresnel = MIN_REFLECTION + (1.0 - MIN_REFLECTION) * pow(1.0 - max(dot(n,e), 0.0), 5.0);
	v = mix(v, skyColor(r), fresnel);

	// Sun highlight (Blinn-Phong)
	vec3 h = normalize(l + e);
	v += sunIntensity * HIGHLIGHT_STRENGTH * pow(max(dot(n,h), 0.0), SHININESS);

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/2.2));
}

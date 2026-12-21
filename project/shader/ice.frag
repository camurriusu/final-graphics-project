in vec3 worldPosition;

out vec3 finalColor;

uniform sampler2D iceTexture;
uniform sampler2D frostTexture;
uniform sampler2D iceNormalMap;
uniform sampler2D frostNormalMap;

const float TILE_SIZE = 24.0;
const float ICE_BRIGHTNESS = 0.4;
const float FROST_BRIGHTNESS = 0.9;
const float FROST_PATCH_SIZE = 30.0;
const float BUMP_STRENGTH = 0.05;
const float FROST_BUMP_STRENGTH = 3.4;
const float MIN_REFLECTION = 0.3;
const float SHININESS = 1400.0;
const float HIGHLIGHT_STRENGTH = 4.0;

void main()
{
	// Mix two sizes of texture to hide repetition
	vec2 uv = worldPosition.xz / TILE_SIZE;
	vec3 color = mix(texture(iceTexture, uv).rgb, texture(iceTexture, uv * 0.23).rgb, 0.5) * ICE_BRIGHTNESS;

	// Frost in patches with uneven edges
	vec3 frost = texture(frostTexture, uv).rgb * FROST_BRIGHTNESS;
	float frostAmount = noise(worldPosition.xz / FROST_PATCH_SIZE) * 0.7 + noise(worldPosition.xz / FROST_PATCH_SIZE * 4.0) * 0.3;
	frostAmount = smoothstep(0.45, 0.7, frostAmount + (frost.r - 0.3) * 0.5);
	color = mix(color, frost, frostAmount);

	// Normal mapping
	vec2 tilt = (texture(iceNormalMap, uv).rg * 2.0 - 1.0) * BUMP_STRENGTH;
	vec2 frostTilt = (texture(frostNormalMap, uv).rg * 2.0 - 1.0) * FROST_BUMP_STRENGTH;
	tilt = mix(tilt, frostTilt, frostAmount);
	vec3 n = normalize(vec3(tilt.x, 1.0, -tilt.y));

	// Lighting
	vec3 l = normalize(sunDirection);
	float cosineRule = max(dot(n,l), 0.0);
	float shadow = shadowAmount(worldPosition, vec3(0.0, 1.0, 0.0));
	vec3 v = color * (ambient + shadow * cosineRule * sunIntensity / PI);

	// Reflect more sky at shallow angles
	vec3 e = normalize(cameraPosition - worldPosition);
	vec3 r = reflect(-e, n);
	r.y = abs(r.y);
	float fresnel = MIN_REFLECTION + (1.0 - MIN_REFLECTION) * pow(1.0 - max(dot(n,e), 0.0), 5.0);

	// Frost is rough, so it reflects less
	float smoothness = 1.0 - 0.8 * frostAmount;
	v = mix(v, skyColor(r), fresnel * smoothness);

	// Sun highlight (Blinn-Phong)
	vec3 h = normalize(l + e);
	v += shadow * sunIntensity * HIGHLIGHT_STRENGTH * pow(max(dot(n,h), 0.0), SHININESS) * smoothness;

	// HDR colour, tone mapped after bloom
	finalColor = applyFog(v, worldPosition);
}

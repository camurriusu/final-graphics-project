#version 330 core

in vec3 worldPosition;

out vec3 finalColor;

uniform vec3 cameraPosition;
uniform vec3 sunDirection;
uniform vec3 sunIntensity;

uniform sampler2D iceTexture;
uniform sampler2D frostTexture;
uniform sampler2D iceNormalMap;
uniform sampler2D frostNormalMap;
uniform sampler2D skyTexture;

// Shadow mapping
uniform sampler2D shadowMaps[2];
uniform mat4 lightSpaceMatrices[2];

// Fog
uniform float fogDistance;
uniform float fogFade;

const float PI = 3.14159265359;
const float TILE_SIZE = 24.0;
const float ICE_BRIGHTNESS = 0.4;
const float FROST_BRIGHTNESS = 0.9;
const float FROST_PATCH_SIZE = 30.0;
const float BUMP_STRENGTH = 0.05;
const float FROST_BUMP_STRENGTH = 3.4;
const float MIN_REFLECTION = 0.3;
const float SHININESS = 1400.0;
const float HIGHLIGHT_STRENGTH = 4.0;

const float FOG_COLOR_HEIGHT = 0.1;
// Far shadow map has bigger pixels, so it needs a bigger bias
const float NEAR_SHADOW_BIAS = 1e-4;
const float FAR_SHADOW_BIAS = 4e-4;
const float MAX_BIAS_SCALE = 20.0;
const vec3 ambient = vec3(0.3, 0.35, 0.45);

// Random number from 0 to 1 for each tile
float random(vec2 tile) {
	return fract(sin(dot(tile, vec2(12.9898, 78.233))) * 43758.5453);
}

// Smooth noise from 0 to 1
float noise(vec2 p) {
	vec2 cell = floor(p);
	vec2 f = smoothstep(0.0, 1.0, fract(p));
	float bottom = mix(random(cell), random(cell + vec2(1, 0)), f.x);
	float top = mix(random(cell + vec2(0, 1)), random(cell + vec2(1, 1)), f.x);
	return mix(bottom, top, f.y);
}

// Lab shadow test on one map, inside says whether the map covers the point
float shadowTest(sampler2D shadowMap, mat4 lightSpaceMatrix, float bias, vec3 position, out bool inside) {
	vec4 lightClip = lightSpaceMatrix * vec4(position, 1.0);
	vec3 ndc = lightClip.xyz / lightClip.w;
	vec3 proj = ndc * 0.5 + 0.5;
	vec2 uv = proj.xy;
	float depth = proj.z;
	float shadow = 1.0;
	// Leave fragments lit if outside light's view
	inside = lightClip.w > 0.0 && uv.x >= 0.0 && uv.x <= 1.0 && uv.y >= 0.0 && uv.y <= 1.0 && depth <= 1.0;
	if (inside) {
		float existingDepth = texture(shadowMap, uv).r;
		shadow = (depth >= existingDepth + bias) ? 0.0 : 1.0;
	}
	return shadow;
}

// Detailed map where it covers the point, otherwise the coarse one
float shadowAmount(vec3 position, vec3 normal) {
	// Bias grows where sunlight grazes the surface, by the tangent of the angle
	float cosTheta = max(dot(normal, normalize(sunDirection)), 0.05);
	float slope = clamp(sqrt(1.0 - cosTheta * cosTheta) / cosTheta, 1.0, MAX_BIAS_SCALE);

	bool inside;
	float shadow = shadowTest(shadowMaps[0], lightSpaceMatrices[0], NEAR_SHADOW_BIAS * slope, position, inside);
	if (inside)
		return shadow;
	return shadowTest(shadowMaps[1], lightSpaceMatrices[1], FAR_SHADOW_BIAS * slope, position, inside);
}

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

// Linear fog only beyond the view distance, on chunks about to be deleted, coloured from the sky in 4 directions
vec3 applyFog(vec3 v, vec3 position) {
	vec3 toPoint = position - cameraPosition;
	float fogAmount = clamp((length(toPoint) - fogDistance) / fogFade, 0.0, 1.0);

	vec3 fogColor = horizonFogColor(toPoint.xz);

	return mix(v, fogColor, fogAmount);
}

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

	v = applyFog(v, worldPosition);

	// HDR colour, tone mapped after bloom
	finalColor = v;
}

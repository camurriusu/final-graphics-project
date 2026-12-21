#version 330 core

in vec3 worldPosition;
in vec3 worldNormal;
in vec2 uv;

out vec3 finalColor;

uniform vec3 sunDirection;
uniform vec3 sunIntensity;

uniform sampler2D textureSampler;
uniform sampler2D normalMap;
uniform sampler2D snowTexture;

// Shadow mapping
uniform sampler2D shadowMaps[2];
uniform mat4 lightSpaceMatrices[2];

uniform sampler2D skyTexture;
uniform vec3 cameraPosition;
// Fog
uniform float fogDistance;
uniform float fogFade;

const float PI = 3.14159265359;
const float BRIGHTNESS = 0.25;
const float BUMP_STRENGTH = 1.5;
const float SNOW_BRIGHTNESS = 2.2;
const float SNOW_TILE_SIZE = 8.0;

const float FOG_COLOR_HEIGHT = 0.1;
// Far shadow map has bigger pixels, so it needs a bigger bias
const float NEAR_SHADOW_BIAS = 1e-4;
const float FAR_SHADOW_BIAS = 4e-4;
const float MAX_BIAS_SCALE = 20.0;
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

void main()
{
	// Remove colour to match black rock
	vec3 color = texture(textureSampler, uv).rgb;
	color = vec3(dot(color, vec3(0.2126, 0.7152, 0.0722))) * BRIGHTNESS;

	// Find directions of texture across surface
	vec3 dx = dFdx(worldPosition);
	vec3 dy = dFdy(worldPosition);
	vec2 uvDx = dFdx(uv);
	vec2 uvDy = dFdy(uv);
	float side = sign(uvDx.x * uvDy.y - uvDy.x * uvDx.y);
	vec3 tangent = normalize(dx * uvDy.y - dy * uvDx.y) * side;
	vec3 bitangent = normalize(dx * uvDy.x - dy * uvDx.x) * side;

	// Normal mapping
	vec2 tilt = (texture(normalMap, uv).rg * 2.0 - 1.0) * BUMP_STRENGTH;
	vec3 n = normalize(normalize(worldNormal) + tangent * tilt.x + bitangent * tilt.y);

	// Little snow on flattest tops
	vec3 snow = texture(snowTexture, worldPosition.xz / SNOW_TILE_SIZE).rgb * SNOW_BRIGHTNESS;
	float snowAmount = smoothstep(0.88, 0.95, n.y + (snow.r - 0.8) * 0.3);
	color = mix(color, snow, snowAmount);

	// Lighting
	vec3 l = normalize(sunDirection);
	float cosineRule = max(dot(n,l), 0.0);
	float shadow = shadowAmount(worldPosition, normalize(worldNormal));
	vec3 v = color * (ambient + shadow * cosineRule * sunIntensity / PI);

	v = applyFog(v, worldPosition);

	// HDR colour, tone mapped after bloom
	finalColor = v;
}

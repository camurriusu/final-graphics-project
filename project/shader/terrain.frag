#version 330 core

in vec3 worldPosition;
in vec3 worldNormal;

out vec3 finalColor;

uniform vec3 sunDirection;
uniform vec3 sunIntensity;
uniform float iceHeight;

uniform sampler2D rockTexture;
uniform sampler2D darkRockTexture;
uniform sampler2D snowTexture;
uniform sampler2D snowFloorTexture;
uniform sampler2D gravelTexture;

uniform sampler2D rockNormalMap;
uniform sampler2D darkRockNormalMap;
uniform sampler2D snowNormalMap;
uniform sampler2D snowFloorNormalMap;
uniform sampler2D gravelNormalMap;
uniform sampler2D rockHeightMap;

// Shadow mapping
uniform sampler2D shadowMaps[2];
uniform mat4 lightSpaceMatrices[2];

uniform sampler2D skyTexture;
uniform vec3 cameraPosition;
// Fog
uniform float fogDistance;
uniform float fogFade;

const float PI = 3.14159265359;
const float TILE_SIZE = 8.0;
const float ROCK_BRIGHTNESS = 0.6;
const vec3 DARK_ROCK_BRIGHTNESS = vec3(0.66, 0.85, 1.17);
const float ROCK_PATCH_SIZE = 40.0;
const float SNOW_BRIGHTNESS = 2.2;
const vec3 SNOW_FLOOR_BRIGHTNESS = vec3(5.7, 5.7, 6.3);
const float SNOW_PATCH_SIZE = 20.0;
const float GRAVEL_BRIGHTNESS = 1.7;
const float SHORE_HEIGHT = 1.0;
const float EDGE_ROUGHNESS = 0.3;
const float ROCK_AVERAGE_HEIGHT = 0.58;
const float BUMP_STRENGTH = 5.0;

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

// Rotate texture and normal map randomly per tile and blend between neighbours
void sampleRotated(sampler2D tex, sampler2D normalMap, vec2 uv, out vec3 color, out vec2 tilt) {
	vec2 tile = floor(uv);
	vec2 blend = smoothstep(0.2, 0.8, fract(uv));
	vec2 dx = dFdx(uv);
	vec2 dy = dFdy(uv);

	// Smallest mipmap holds average of whole image
	vec2 average = textureLod(normalMap, uv, 20.0).rg;

	color = vec3(0.0);
	tilt = vec2(0.0);
	for (int i = 0; i <= 1; ++i) {
		for (int j = 0; j <= 1; ++j) {
			float angle = random(tile + vec2(i, j)) * 2.0 * PI;
			mat2 rotation = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
			float weight = (i == 0 ? 1.0 - blend.x : blend.x) * (j == 0 ? 1.0 - blend.y : blend.y);
			color += weight * textureGrad(tex, rotation * uv, rotation * dx, rotation * dy).rgb;

			// Green points up the image, so flip it to match uv
			vec2 bump = (textureGrad(normalMap, rotation * uv, rotation * dx, rotation * dy).rg - average) * 2.0;
			bump.y = -bump.y;

			// Undo rotation
			tilt += weight * (transpose(rotation) * bump);
		}
	}
}

void main()
{
	vec3 n = normalize(worldNormal);

	// Textures
	vec2 uv = worldPosition.xz / TILE_SIZE;
	vec3 rock, darkRock, snow, snowFloor, gravel, rockHeight;
	vec2 rockTilt, darkRockTilt, snowTilt, snowFloorTilt, gravelTilt;
	sampleRotated(rockTexture, rockNormalMap, uv, rock, rockTilt);
	sampleRotated(darkRockTexture, darkRockNormalMap, uv, darkRock, darkRockTilt);
	sampleRotated(rockHeightMap, rockNormalMap, uv, rockHeight, rockTilt);
	sampleRotated(snowTexture, snowNormalMap, uv, snow, snowTilt);
	sampleRotated(snowFloorTexture, snowFloorNormalMap, uv, snowFloor, snowFloorTilt);
	sampleRotated(gravelTexture, gravelNormalMap, uv, gravel, gravelTilt);
	rock *= ROCK_BRIGHTNESS;
	darkRock *= DARK_ROCK_BRIGHTNESS;
	snow *= SNOW_BRIGHTNESS;
	snowFloor *= SNOW_FLOOR_BRIGHTNESS;
	gravel *= GRAVEL_BRIGHTNESS;

	// Mix both rock textures in patches
	float darkRockAmount = smoothstep(0.4, 0.6, noise(worldPosition.xz / ROCK_PATCH_SIZE));
	rock = mix(rock, darkRock, darkRockAmount);
	rockTilt = mix(rockTilt, darkRockTilt, darkRockAmount);

	// Mix both snow textures in patches
	float floorAmount = smoothstep(0.3, 0.7, noise(worldPosition.xz / SNOW_PATCH_SIZE));
	snow = mix(snow, snowFloor, floorAmount);
	snowTilt = mix(snowTilt, snowFloorTilt, floorAmount);

	// Gravel on lake shores, with uneven width
	float shoreHeight = worldPosition.y - iceHeight;
	shoreHeight += (noise(worldPosition.xz / 8.0) - 0.5) * 2.0;
	shoreHeight += (rockHeight.r - ROCK_AVERAGE_HEIGHT) * 3.0;
	float gravelAmount = 1.0 - smoothstep(SHORE_HEIGHT - 0.3, SHORE_HEIGHT + 0.3, shoreHeight);
	vec3 ground = mix(snow, gravel, gravelAmount);
	vec2 groundTilt = mix(snowTilt, gravelTilt, gravelAmount);

	// Snow on flat ground and rock on steep slopes
	float steepness = 1.0 - n.y;

	// Snow stays in cracks and raised rock shows first
	steepness += (rockHeight.r - ROCK_AVERAGE_HEIGHT) * EDGE_ROUGHNESS;
	float rockAmount = smoothstep(0.13, 0.17, steepness);
	vec3 color = mix(ground, rock, rockAmount);

	// Normal mapping
	vec2 tilt = mix(groundTilt, rockTilt, rockAmount);
	n = normalize(n + vec3(tilt.x, 0.0, tilt.y) * BUMP_STRENGTH);

	// Lighting
	vec3 l = normalize(sunDirection);
	float cosineRule = max(dot(n,l), 0.0);
	float shadow = shadowAmount(worldPosition, normalize(worldNormal));
	vec3 v = color * (ambient + shadow * cosineRule * sunIntensity / PI);

	v = applyFog(v, worldPosition);

	// HDR colour, tone mapped after bloom
	finalColor = v;
}

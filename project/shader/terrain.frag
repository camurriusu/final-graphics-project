in vec3 worldPosition;
in vec3 worldNormal;

out vec3 finalColor;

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

const float TILE_SIZE = 8.0;
const vec3 ROCK_BRIGHTNESS = vec3(0.6);
const vec3 DARK_ROCK_BRIGHTNESS = vec3(0.66, 0.85, 1.17);
const float ROCK_PATCH_SIZE = 40.0;
const vec3 SNOW_BRIGHTNESS = vec3(2.2);
const vec3 SNOW_FLOOR_BRIGHTNESS = vec3(5.7, 5.7, 6.3);
const float SNOW_PATCH_SIZE = 20.0;
const vec3 GRAVEL_BRIGHTNESS = vec3(1.7);
const float SHORE_HEIGHT = 1.0;
const float SHORE_PATCH_SIZE = 8.0;
const float EDGE_ROUGHNESS = 0.3;
const float ROCK_AVERAGE_HEIGHT = 0.58;
const float BUMP_STRENGTH = 5.0;

// The 4 closest tiles, each with a random rotation and a weight to blend them
vec2 uv, uvDx, uvDy;
mat2 rotations[4];
float weights[4];

void findTiles() {
	uv = worldPosition.xz / TILE_SIZE;
	uvDx = dFdx(uv);
	uvDy = dFdy(uv);

	vec2 blend = smoothstep(0.2, 0.8, fract(uv));
	for (int i = 0; i < 4; ++i) {
		vec2 corner = vec2(i % 2, i / 2);
		float angle = random(floor(uv) + corner) * 2.0 * PI;
		rotations[i] = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));

		vec2 weight = mix(1.0 - blend, blend, corner);
		weights[i] = weight.x * weight.y;
	}
}

// Texture blended between the rotated tiles
vec3 sampleColor(sampler2D tex) {
	vec3 color = vec3(0.0);
	for (int i = 0; i < 4; ++i) {
		if (weights[i] > 0.0)
			color += weights[i] * textureGrad(tex, rotations[i] * uv, rotations[i] * uvDx, rotations[i] * uvDy).rgb;
	}
	return color;
}

// Same for a normal map, giving how far the normal leans in x and z
vec2 sampleTilt(sampler2D normalMap) {
	// Smallest mipmap holds average of whole image
	vec2 average = textureLod(normalMap, uv, 20.0).rg;

	vec2 tilt = vec2(0.0);
	for (int i = 0; i < 4; ++i) {
		if (weights[i] > 0.0) {
			// Green points up the image, so flip it to match uv
			vec2 bump = textureGrad(normalMap, rotations[i] * uv, rotations[i] * uvDx, rotations[i] * uvDy).rg - average;
			bump *= vec2(2.0, -2.0);

			// Undo rotation
			tilt += weights[i] * (transpose(rotations[i]) * bump);
		}
	}
	return tilt;
}

// Add a material to the mix, skipping ones that can't be seen here
void addMaterial(sampler2D tex, sampler2D normalMap, vec3 brightness, float amount, inout vec3 color, inout vec2 tilt) {
	if (amount > 0.0) {
		color += amount * brightness * sampleColor(tex);
		tilt += amount * sampleTilt(normalMap);
	}
}

void main() {
	vec3 normal = normalize(worldNormal);
	findTiles();
	float rockHeight = sampleColor(rockHeightMap).r - ROCK_AVERAGE_HEIGHT;

	// Snow on flat ground and rock on steep slopes, snow stays in cracks and raised rock shows first
	float steepness = 1.0 - normal.y + rockHeight * EDGE_ROUGHNESS;
	float rock = smoothstep(0.13, 0.17, steepness);

	// Gravel on lake shores, with uneven width
	float shoreHeight = worldPosition.y - iceHeight;
	shoreHeight += (noise(worldPosition.xz / SHORE_PATCH_SIZE) - 0.5) * 2.0;
	shoreHeight += rockHeight * 3.0;
	float gravel = (1.0 - rock) * (1.0 - smoothstep(SHORE_HEIGHT - 0.3, SHORE_HEIGHT + 0.3, shoreHeight));
	float snow = 1.0 - rock - gravel;

	// Patches of the second rock and snow textures
	float darkRock = smoothstep(0.4, 0.6, noise(worldPosition.xz / ROCK_PATCH_SIZE));
	float snowFloor = smoothstep(0.3, 0.7, noise(worldPosition.xz / SNOW_PATCH_SIZE));

	vec3 color = vec3(0.0);
	vec2 tilt = vec2(0.0);
	addMaterial(rockTexture, rockNormalMap, ROCK_BRIGHTNESS, rock * (1.0 - darkRock), color, tilt);
	addMaterial(darkRockTexture, darkRockNormalMap, DARK_ROCK_BRIGHTNESS, rock * darkRock, color, tilt);
	addMaterial(snowTexture, snowNormalMap, SNOW_BRIGHTNESS, snow * (1.0 - snowFloor), color, tilt);
	addMaterial(snowFloorTexture, snowFloorNormalMap, SNOW_FLOOR_BRIGHTNESS, snow * snowFloor, color, tilt);
	addMaterial(gravelTexture, gravelNormalMap, GRAVEL_BRIGHTNESS, gravel, color, tilt);

	// Normal mapping
	vec3 n = normalize(normal + vec3(tilt.x, 0.0, tilt.y) * BUMP_STRENGTH);

	// Lighting, tone mapped after bloom
	vec3 v = diffuseLight(color, n, shadowAmount(worldPosition, normal));
	finalColor = applyFog(v, worldPosition);
}

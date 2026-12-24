in vec3 worldPosition;
in vec3 worldNormal;

out vec3 finalColor;

uniform float iceHeight;
uniform float rockSteepness;
uniform float rockEdgeWidth;
uniform float edgeRoughness;
uniform float tileSize;
uniform float bumpStrength;
uniform float rockBrightness;
uniform float snowBrightness;
uniform float gravelBrightness;
uniform float rockPatchSize;
uniform float snowPatchSize;
uniform float shoreHeight;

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

// Match the second rock and snow textures to the first ones
const vec3 DARK_ROCK_TINT = vec3(1.1, 1.417, 1.95);
const vec3 SNOW_FLOOR_TINT = vec3(2.59, 2.59, 2.864);
const float SHORE_PATCH_SIZE = 8.0;
const float ROCK_AVERAGE_HEIGHT = 0.58;

// The 4 closest tiles, each with a random rotation and a weight to blend them
vec2 uv, uvDx, uvDy;
mat2 rotations[4];
float weights[4];

void findTiles() {
	uv = worldPosition.xz / tileSize;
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
	float steepness = 1.0 - normal.y + rockHeight * edgeRoughness;
	float rock = smoothstep(rockSteepness - rockEdgeWidth * 0.5, rockSteepness + rockEdgeWidth * 0.5, steepness);

	// Gravel on lake shores, with uneven width
	float aboveIce = worldPosition.y - iceHeight;
	aboveIce += (noise(worldPosition.xz / SHORE_PATCH_SIZE) - 0.5) * 2.0;
	aboveIce += rockHeight * 3.0;
	float gravel = (1.0 - rock) * (1.0 - smoothstep(shoreHeight - 0.3, shoreHeight + 0.3, aboveIce));
	float snow = 1.0 - rock - gravel;

	// Patches of the second rock and snow textures
	float darkRock = smoothstep(0.4, 0.6, noise(worldPosition.xz / rockPatchSize));
	float snowFloor = smoothstep(0.3, 0.7, noise(worldPosition.xz / snowPatchSize));

	vec3 color = vec3(0.0);
	vec2 tilt = vec2(0.0);
	addMaterial(rockTexture, rockNormalMap, vec3(rockBrightness), rock * (1.0 - darkRock), color, tilt);
	addMaterial(darkRockTexture, darkRockNormalMap, rockBrightness * DARK_ROCK_TINT, rock * darkRock, color, tilt);
	addMaterial(snowTexture, snowNormalMap, vec3(snowBrightness), snow * (1.0 - snowFloor), color, tilt);
	addMaterial(snowFloorTexture, snowFloorNormalMap, snowBrightness * SNOW_FLOOR_TINT, snow * snowFloor, color, tilt);
	addMaterial(gravelTexture, gravelNormalMap, vec3(gravelBrightness), gravel, color, tilt);

	// Normal mapping
	vec3 n = normalize(normal + vec3(tilt.x, 0.0, tilt.y) * bumpStrength);

	// Lighting, tone mapped after bloom
	vec3 v = diffuseLight(color, n, shadowAmount(worldPosition, normal));
	finalColor = applyFog(v, worldPosition);
}

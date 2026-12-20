#version 330 core

in vec3 worldPosition;
in vec3 worldNormal;

out vec3 finalColor;

uniform vec3 sunDirection;
uniform vec3 sunIntensity;

uniform sampler2D rockTexture;
uniform sampler2D snowTexture;
uniform sampler2D snowFloorTexture;

uniform sampler2D rockNormalMap;
uniform sampler2D snowNormalMap;
uniform sampler2D snowFloorNormalMap;
uniform sampler2D rockHeightMap;

const float PI = 3.14159265359;
const float TILE_SIZE = 8.0;
const float ROCK_BRIGHTNESS = 0.6;
const float SNOW_BRIGHTNESS = 2.2;
const float EDGE_ROUGHNESS = 0.3;
const float ROCK_AVERAGE_HEIGHT = 0.58;
const float BUMP_STRENGTH = 4.0;
const vec3 ambient = vec3(0.3, 0.35, 0.45);

// Random number from 0 to 1 for each tile
float random(vec2 tile) {
	return fract(sin(dot(tile, vec2(12.9898, 78.233))) * 43758.5453);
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
	vec3 rock, snow, snowFloor, rockHeight;
	vec2 rockTilt, snowTilt, snowFloorTilt;
	sampleRotated(rockTexture, rockNormalMap, uv, rock, rockTilt);
	sampleRotated(rockHeightMap, rockNormalMap, uv, rockHeight, rockTilt);
	sampleRotated(snowTexture, snowNormalMap, uv, snow, snowTilt);
	sampleRotated(snowFloorTexture, snowFloorNormalMap, uv, snowFloor, snowFloorTilt);
	rock *= ROCK_BRIGHTNESS;
	snow *= SNOW_BRIGHTNESS;
	snowFloor *= SNOW_BRIGHTNESS;

	// Snow on flat ground and rock on steep slopes
	float steepness = 1.0 - n.y;

	// Snow stays in cracks and raised rock shows first
	steepness += (rockHeight.r - ROCK_AVERAGE_HEIGHT) * EDGE_ROUGHNESS;
	float floorAmount = smoothstep(0.08, 0.12, steepness);
	float rockAmount = smoothstep(0.13, 0.17, steepness);
	vec3 color = mix(mix(snow, snowFloor, floorAmount), rock, rockAmount);

	// Normal mapping
	vec2 tilt = mix(mix(snowTilt, snowFloorTilt, floorAmount), rockTilt, rockAmount);
	n = normalize(n + vec3(tilt.x, 0.0, tilt.y) * BUMP_STRENGTH);

	// Lighting
	vec3 l = normalize(sunDirection);
	float cosineRule = max(dot(n,l), 0.0);
	vec3 v = color * (ambient + cosineRule * sunIntensity / PI);

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/2.2));
}

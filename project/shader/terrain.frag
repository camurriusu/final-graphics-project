#version 330 core

in vec3 worldPosition;
in vec3 worldNormal;

out vec3 finalColor;

uniform vec3 sunDirection;
uniform vec3 sunIntensity;

uniform sampler2D rockTexture;
uniform sampler2D snowTexture;
uniform sampler2D snowFloorTexture;

const float PI = 3.14159265359;
const float TILE_SIZE = 8.0;
const float ROCK_BRIGHTNESS = 0.6;
const float SNOW_BRIGHTNESS = 2.2;
const float EDGE_ROUGHNESS = 0.3;
const vec3 ambient = vec3(0.3, 0.35, 0.45);

// Random number from 0 to 1 for each tile
float random(vec2 tile) {
	return fract(sin(dot(tile, vec2(12.9898, 78.233))) * 43758.5453);
}

// Rotate texture randomly per tile and blend between neighbours
vec3 textureRotated(sampler2D tex, vec2 uv) {
	vec2 tile = floor(uv);
	vec2 blend = smoothstep(0.2, 0.8, fract(uv));
	vec2 dx = dFdx(uv);
	vec2 dy = dFdy(uv);

	vec3 result = vec3(0.0);
	for (int i = 0; i <= 1; ++i) {
		for (int j = 0; j <= 1; ++j) {
			float angle = random(tile + vec2(i, j)) * 2.0 * PI;
			mat2 rotation = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
			float weight = (i == 0 ? 1.0 - blend.x : blend.x) * (j == 0 ? 1.0 - blend.y : blend.y);
			result += weight * textureGrad(tex, rotation * uv, rotation * dx, rotation * dy).rgb;
		}
	}
	return result;
}

void main()
{
	vec3 n = normalize(worldNormal);

	// Textures
	vec2 uv = worldPosition.xz / TILE_SIZE;
	vec3 rock = textureRotated(rockTexture, uv) * ROCK_BRIGHTNESS;
	vec3 snow = textureRotated(snowTexture, uv) * SNOW_BRIGHTNESS;
	vec3 snowFloor = textureRotated(snowFloorTexture, uv) * SNOW_BRIGHTNESS;

	// Snow on flat ground and rock on steep slopes
	float steepness = 1.0 - n.y;
	steepness += (texture(snowFloorTexture, uv * 0.3).r - 0.15) * EDGE_ROUGHNESS;
	vec3 color = mix(snow, snowFloor, smoothstep(0.06, 0.12, steepness));
	color = mix(color, rock, smoothstep(0.12, 0.2, steepness));

	// Lighting
	vec3 l = normalize(sunDirection);
	float cosineRule = max(dot(n,l), 0.0);
	vec3 v = color * (ambient + cosineRule * sunIntensity / PI);

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/2.2));
}

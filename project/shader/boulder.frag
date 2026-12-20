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

const float PI = 3.14159265359;
const float BRIGHTNESS = 0.25;
const float BUMP_STRENGTH = 1.5;
const float SNOW_BRIGHTNESS = 2.2;
const float SNOW_TILE_SIZE = 8.0;
const vec3 ambient = vec3(0.3, 0.35, 0.45);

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
	vec3 v = color * (ambient + cosineRule * sunIntensity / PI);

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/2.2));
}

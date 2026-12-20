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
uniform sampler2D shadowMap;
uniform mat4 lightSpaceMatrix;

const float PI = 3.14159265359;
const float BRIGHTNESS = 0.25;
const float BUMP_STRENGTH = 1.5;
const float SNOW_BRIGHTNESS = 2.2;
const float SNOW_TILE_SIZE = 8.0;
const float SHADOW_BIAS = 0.0005;
const float MAX_BIAS_SCALE = 20.0;
const vec3 ambient = vec3(0.3, 0.35, 0.45);

// Shadow mapping
float shadowAmount(vec3 position, vec3 normal) {
	vec4 lightClip = lightSpaceMatrix * vec4(position, 1.0);
	vec3 proj = lightClip.xyz / lightClip.w * 0.5 + 0.5;

	// Leave lit if outside light's view
	if (proj.z > 1.0)
		return 1.0;

	// Larger bias where sunlight grazes the surface
	float cosTheta = max(dot(normal, normalize(sunDirection)), 0.05);
	float slope = sqrt(1.0 - cosTheta * cosTheta) / cosTheta;
	float bias = SHADOW_BIAS * clamp(slope, 1.0, MAX_BIAS_SCALE);

	float existingDepth = texture(shadowMap, proj.xy).r;
	return (proj.z - bias > existingDepth) ? 0.0 : 1.0;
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

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/2.2));
}

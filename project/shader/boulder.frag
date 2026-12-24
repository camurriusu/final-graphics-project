in vec3 worldPosition;
in vec3 worldNormal;
in vec2 uv;

out vec3 finalColor;

uniform sampler2D textureSampler;
uniform sampler2D normalMap;
uniform sampler2D snowTexture;

uniform float brightness;
uniform float bumpStrength;
uniform float snowBrightness;

const float SNOW_TILE_SIZE = 8.0;

void main() {
	// Remove colour to match black rock
	vec3 color = texture(textureSampler, uv).rgb;
	color = vec3(dot(color, vec3(0.2126, 0.7152, 0.0722))) * brightness;

	// Normal mapping
	vec3 normal = normalize(worldNormal);
	vec2 tilt = (texture(normalMap, uv).rg * 2.0 - 1.0) * bumpStrength;
	vec3 n = tiltNormal(normal, tilt, worldPosition, uv);

	// Little snow on flattest tops
	vec3 snow = texture(snowTexture, worldPosition.xz / SNOW_TILE_SIZE).rgb * snowBrightness;
	float snowAmount = smoothstep(0.88, 0.95, n.y + (snow.r - 0.8) * 0.3);
	color = mix(color, snow, snowAmount);

	// Lighting, tone mapped after bloom
	vec3 v = diffuseLight(color, n, shadowAmount(worldPosition, normal));
	finalColor = applyFog(v, worldPosition);
}

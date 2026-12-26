in vec3 worldPosition;
in vec3 worldNormal;
in vec2 uv;

out vec3 finalColor;

uniform sampler2D textureSampler;
uniform sampler2D normalMap;
uniform sampler2D snowTexture;
uniform sampler2D materialMap;

uniform float brightness;
uniform float bumpStrength;
uniform float snowBrightness;

void main() {
	// Remove colour to match black rock
	vec3 color = texture(textureSampler, uv).rgb;
	color = vec3(dot(color, vec3(0.2126, 0.7152, 0.0722))) * brightness;

	// Normal mapping
	vec3 normal = normalize(worldNormal);
	vec2 tilt = (texture(normalMap, uv).rg * 2.0 - 1.0) * bumpStrength;
	vec3 n = tiltNormal(normal, tilt, worldPosition, uv);

	// Roughness is stored in green
	float roughness = texture(materialMap, uv).g;
	color = addSnow(color, roughness, n, worldPosition, snowTexture, snowBrightness);

	// Lighting, tone mapped after bloom
	float shadow = shadowAmount(worldPosition, normal);
	vec3 v = diffuseLight(color, n, shadow) + specularLight(NON_METAL_SPECULAR, roughness, n, worldPosition, shadow);
	finalColor = applyFog(v, worldPosition);
}

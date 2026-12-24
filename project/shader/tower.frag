in vec3 worldPosition;
in vec3 worldNormal;
in vec2 uv;

out vec3 finalColor;

uniform sampler2D textureSampler;
uniform sampler2D normalMap;
uniform sampler2D snowTexture;

uniform float snowBrightness;

void main() {
	vec3 color = texture(textureSampler, uv).rgb;

	// Normal mapping
	vec3 normal = normalize(worldNormal);
	vec2 tilt = texture(normalMap, uv).rg * 2.0 - 1.0;
	vec3 n = tiltNormal(normal, tilt, worldPosition, uv);

	color = addSnow(color, n, worldPosition, snowTexture, snowBrightness);

	// Lighting, tone mapped after bloom
	vec3 v = diffuseLight(color, n, shadowAmount(worldPosition, normal));
	finalColor = applyFog(v, worldPosition);
}

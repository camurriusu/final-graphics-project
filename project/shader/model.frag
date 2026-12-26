in vec3 worldPosition;
in vec3 worldNormal;
in vec2 uv;

out vec3 finalColor;

uniform sampler2D textureSampler;
uniform sampler2D normalMap;
uniform sampler2D materialMap;

// 1 if the material map has a specular colour and glossiness, 0 if roughness and metal
uniform float hasSpecularColor;

void main() {
	vec3 color = texture(textureSampler, uv).rgb;

	// Normal mapping
	vec3 normal = normalize(worldNormal);
	vec2 tilt = texture(normalMap, uv).rg * 2.0 - 1.0;
	vec3 n = tiltNormal(normal, tilt, worldPosition, uv);

	// Metal reflects its own colour
	vec4 material = texture(materialMap, uv);
	vec3 specular = mix(NON_METAL_SPECULAR, color, material.b);
	float roughness = material.g;
	if (hasSpecularColor == 1.0) {
		specular = material.rgb;
		roughness = 1.0 - material.a;
	}

	// Lighting, tone mapped after bloom
	float shadow = shadowAmount(worldPosition, normal);
	vec3 v = diffuseLight(color, n, shadow) + specularLight(specular, roughness, n, worldPosition, shadow);
	finalColor = applyFog(v, worldPosition);
}

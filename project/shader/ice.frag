in vec3 worldPosition;

out vec3 finalColor;

uniform sampler2D iceTexture;
uniform sampler2D frostTexture;
uniform sampler2D iceNormalMap;
uniform sampler2D frostNormalMap;
uniform sampler2D iceRoughnessMap;
uniform sampler2D frostRoughnessMap;

uniform float rayTracing;
uniform float iceTileSize;
uniform float iceBrightness;
uniform float frostBrightness;
uniform float frostPatchSize;
uniform float iceBumps;
uniform float frostBumps;
uniform float minReflection;

void main() {
	// Mix two sizes of texture to hide repetition
	vec2 uv = worldPosition.xz / iceTileSize;
	vec3 color = mix(texture(iceTexture, uv).rgb, texture(iceTexture, uv * 0.23).rgb, 0.5) * iceBrightness;

	// Frost in patches with uneven edges
	vec3 frost = texture(frostTexture, uv).rgb * frostBrightness;
	float frostAmount = noise(worldPosition.xz / frostPatchSize) * 0.7 + noise(worldPosition.xz / frostPatchSize * 4.0) * 0.3;
	frostAmount = smoothstep(0.45, 0.7, frostAmount + (frost.r - 0.3) * 0.5);
	color = mix(color, frost, frostAmount);

	// Normal mapping
	vec2 tilt = (texture(iceNormalMap, uv).rg * 2.0 - 1.0) * iceBumps;
	vec2 frostTilt = (texture(frostNormalMap, uv).rg * 2.0 - 1.0) * frostBumps;
	tilt = mix(tilt, frostTilt, frostAmount);
	vec3 n = normalize(vec3(tilt.x, 1.0, -tilt.y));

	// Lighting
	float shadow = shadowAmount(worldPosition, vec3(0.0, 1.0, 0.0));
	vec3 v = diffuseLight(color, n, shadow);

	// Reflect more at shallow angles
	vec3 e = normalize(cameraPosition - worldPosition);
	vec3 r = reflect(-e, n);
	r.y = abs(r.y);
	vec3 fresnel = schlick(vec3(minReflection), dot(n, e));

	// Frost is rough, so it reflects less
	float smoothness = 1.0 - 0.8 * frostAmount;
	vec3 reflection = rayTracing == 1.0 ? traceColor(worldPosition, r, distance(cameraPosition, worldPosition)) : skyColor(r);
	v = mix(v, reflection, fresnel * smoothness);

	// Sun highlight, reflecting the same share of light as the mirror
	float roughness = mix(texture(iceRoughnessMap, uv).r, texture(frostRoughnessMap, uv).r, frostAmount);
	v += specularLight(vec3(minReflection), roughness, n, worldPosition, shadow) * smoothness;

	// Tone mapped after bloom
	finalColor = applyFog(v, worldPosition);
}

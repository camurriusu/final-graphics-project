#version 330 core

// Put before the other fragment shaders by LoadShadersFromFile

uniform vec3 sunDirection;
uniform vec3 sunIntensity;
uniform vec3 ambient;
uniform float specularIntensity;
uniform float schlickFresnel;
uniform float smithGeometry;
uniform vec3 cameraPosition;
uniform sampler2D skyTexture;

// Shadow mapping
uniform sampler2DShadow shadowMaps[3];
uniform mat4 lightSpaceMatrices[3];
uniform float shadowsOn;
uniform float shadowBlur;

// Ray traced shadows, for each pixel of the screen
uniform sampler2D softShadowTexture;
uniform float tracedShadows;

// Far shadow map has bigger pixels, so blurring it needs a bigger bias
uniform float nearShadowBias;
uniform float farShadowBias;
uniform float maxBiasScale;

// Fog
uniform float fogDistance;
uniform float fogFade;
uniform float fogColorHeight;

const float PI = 3.14159265359;

// Specular colour of anything that isn't metal
const vec3 NON_METAL_SPECULAR = vec3(0.04);

// Match the second rock and snow textures of the terrain to the first ones
const vec3 DARK_ROCK_TINT = vec3(1.1, 1.417, 1.95);
const vec3 SNOW_FLOOR_TINT = vec3(2.59, 2.59, 2.864);
const float SHORE_PATCH_SIZE = 8.0;
const float ROCK_AVERAGE_HEIGHT = 0.58;

// Snow on boulders and towers
const float SNOW_TILE_SIZE = 8.0;


// Undo gamma and tone mapping, so the sky image matches the HDR scene
vec3 toHDR(vec3 c) {
	c = pow(c, vec3(2.2));
	return c / max(1.0 - c, 0.05);
}

// Find sky colour in a direction, using same layout as skybox
vec3 skyColor(vec3 d) {
	vec3 a = abs(d);
	float longest = max(a.x, max(a.y, a.z));

	// Stay inside each face
	d = d / longest * 0.999;

	vec2 uv;
	if (longest == a.y)
		uv = vec2(0.375 - d.x / 8.0, d.y > 0.0 ? (1.0 + d.z) / 6.0 : (5.0 - d.z) / 6.0);
	else if (longest == a.z)
		uv = vec2(d.z > 0.0 ? 0.375 - d.x / 8.0 : 0.875 + d.x / 8.0, 0.5 - d.y / 6.0);
	else
		uv = vec2(d.x > 0.0 ? 0.125 + d.z / 8.0 : 0.625 - d.z / 8.0, 0.5 - d.y / 6.0);

	return toHDR(textureLod(skyTexture, uv, 0.0).rgb);
}

// Sky colour just above the horizon
vec3 horizonColor(vec2 d) {
	return skyColor(vec3(d.x, fogColorHeight, d.y));
}

// Blend horizon colours towards the sun, away from it and on both sides
vec3 horizonFogColor(vec3 direction) {
	vec2 sunSide = normalize(sunDirection.xz);
	vec2 side = vec2(-sunSide.y, sunSide.x);
	vec3 front = horizonColor(sunSide);
	vec3 back = horizonColor(-sunSide);
	vec3 left = horizonColor(side);
	vec3 right = horizonColor(-side);

	// Average of all sides when looking straight down
	vec3 down = (front + back + left + right) / 4.0;

	// Squared cosines add up to 1
	direction = normalize(direction);
	float a = dot(direction.xz, sunSide);
	float b = dot(direction.xz, side);
	return (a > 0.0 ? front : back) * a * a
		+ (b > 0.0 ? left : right) * b * b
		+ down * direction.y * direction.y;
}

// Linear fog beyond the view distance
vec3 addFog(vec3 v, vec3 direction, float distance) {
	float fogAmount = clamp((distance - fogDistance) / fogFade, 0.0, 1.0);
	if (fogAmount == 0.0)
		return v;
	return mix(v, horizonFogColor(direction), fogAmount);
}

vec3 applyFog(vec3 v, vec3 position) {
	vec3 toPoint = position - cameraPosition;
	return addFog(v, toPoint, length(toPoint));
}

// Compare depth with a shadow map, averaging 4 smoothed lookups to blur the edges
float shadowTest(sampler2DShadow shadowMap, vec3 proj, float bias) {
	vec2 texel = 1.0 / textureSize(shadowMap, 0);
	float lit = 0.0;
	for (int i = 0; i < 4; ++i) {
		vec2 offset = vec2(i % 2, i / 2) - 0.5;
		lit += texture(shadowMap, vec3(proj.xy + offset * texel * shadowBlur, proj.z - bias));
	}
	return lit / 4.0;
}

// 0 in shadow, 1 in sunlight
float mapShadow(vec3 position, vec3 normal) {
	if (shadowsOn == 0.0)
		return 1.0;

	// Bias grows where sunlight grazes the surface, by the tangent of the angle
	float cosTheta = max(dot(normal, sunDirection), 0.05);
	float slope = clamp(sqrt(1.0 - cosTheta * cosTheta) / cosTheta, 1.0, maxBiasScale);

	// Drone
	float droneLit = 1.0;
	vec3 droneProj = (lightSpaceMatrices[2] * vec4(position, 1.0)).xyz * 0.5 + 0.5;
	if (droneProj == clamp(droneProj, 0.0, 1.0))
		droneLit = shadowTest(shadowMaps[2], droneProj, nearShadowBias * slope);

	// Near map where it covers the point, otherwise far map
	vec3 nearProj = (lightSpaceMatrices[0] * vec4(position, 1.0)).xyz * 0.5 + 0.5;
	if (nearProj == clamp(nearProj, 0.0, 1.0))
		return min(droneLit, shadowTest(shadowMaps[0], nearProj, nearShadowBias * slope));

	vec3 farProj = (lightSpaceMatrices[1] * vec4(position, 1.0)).xyz * 0.5 + 0.5;
	return min(droneLit, shadowTest(shadowMaps[1], farProj, farShadowBias * slope));
}

// Same for the surface seen at this pixel, ray traced if turned on
float shadowAmount(vec3 position, vec3 normal) {
	if (tracedShadows == 1.0)
		return texelFetch(softShadowTexture, ivec2(gl_FragCoord.xy), 0).r;
	return mapShadow(position, normal);
}

// Lean a normal by the red and green of a normal map
vec3 tiltNormal(vec3 normal, vec2 tilt, vec3 position, vec2 uv) {
	// Find directions of texture across surface
	vec3 dx = dFdx(position);
	vec3 dy = dFdy(position);
	vec2 uvDx = dFdx(uv);
	vec2 uvDy = dFdy(uv);
	float side = sign(uvDx.x * uvDy.y - uvDy.x * uvDx.y);
	vec3 tangent = normalize(dx * uvDy.y - dy * uvDx.y) * side;

	// Points up the image, like green in the normal map
	vec3 bitangent = normalize(dx * uvDy.x - dy * uvDx.x) * side;

	return normalize(normal + tangent * tilt.x + bitangent * tilt.y);
}

// Little snow on flattest tops, which is not shiny
vec3 addSnow(vec3 color, inout float roughness, vec3 n, vec3 position, sampler2D snowTexture, float brightness) {
	vec3 snow = texture(snowTexture, position.xz / SNOW_TILE_SIZE).rgb * brightness;
	float snowAmount = smoothstep(0.88, 0.95, n.y + (snow.r - 0.8) * 0.3);
	roughness = mix(roughness, 1.0, snowAmount);
	return mix(color, snow, snowAmount);
}

// Matte surface lit by the sun and the sky
vec3 diffuseLight(vec3 color, vec3 n, float shadow) {
	float cosineRule = max(dot(n, sunDirection), 0.0);
	return color * (ambient + shadow * cosineRule * sunIntensity / PI);
}

// Surfaces reflect more at shallow angles (Schlick), specular is the amount from straight above
vec3 schlick(vec3 specular, float cosine) {
	return specular + (1.0 - specular) * pow(1.0 - clamp(cosine, 0.0, 1.0), 5.0);
}

// Share of tiny bumps that are not hidden from a direction, less on rough surfaces (Smith, Beckmann)
float visibleBumps(float cosine, float alpha) {
	float c = cosine / (alpha * sqrt(max(1.0 - cosine * cosine, 0.0001)));
	if (c >= 1.6)
		return 1.0;
	return (3.535 * c + 2.181 * c * c) / (1.0 + 2.276 * c + 2.577 * c * c);
}

// Sun highlight (Blinn-Phong), small and bright on smooth surfaces, wide and faint on rough ones
vec3 specularLight(vec3 specular, float roughness, vec3 n, vec3 position, float shadow) {
	vec3 e = normalize(cameraPosition - position);
	vec3 h = normalize(sunDirection + e);
	float sunCosine = max(dot(n, sunDirection), 0.0);
	float cameraCosine = max(dot(n, e), 0.001);

	// Very smooth surfaces would flicker
	float alpha = pow(max(roughness, 0.2), 2.0);
	float shininess = 2.0 / (alpha * alpha) - 2.0;

	// Bumps that face the right way, and are seen by both the sun and the camera
	float facing = (shininess + 2.0) / (2.0 * PI) * pow(max(dot(n, h), 0.001), shininess);
	float visible = sunCosine * cameraCosine;
	if (smithGeometry == 1.0)
		visible = visibleBumps(sunCosine, alpha) * visibleBumps(cameraCosine, alpha);

	vec3 fresnel = schlickFresnel == 1.0 ? schlick(specular, dot(e, h)) : specular;

	// Cook-Torrance, the angle of the sunlight cancels out
	return fresnel * specularIntensity * shadow * sunIntensity * facing * visible / (4.0 * cameraCosine);
}

// Random number from 0 to 1 for each tile
float random(vec2 tile) {
	return fract(sin(dot(tile, vec2(12.9898, 78.233))) * 43758.5453);
}

// Smooth noise from 0 to 1
float noise(vec2 p) {
	vec2 cell = floor(p);
	vec2 f = smoothstep(0.0, 1.0, fract(p));
	float bottom = mix(random(cell), random(cell + vec2(1, 0)), f.x);
	float top = mix(random(cell + vec2(0, 1)), random(cell + vec2(1, 1)), f.x);
	return mix(bottom, top, f.y);
}

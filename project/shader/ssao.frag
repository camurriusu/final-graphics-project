#version 330 core

in vec2 uv;

out vec3 finalColor;

uniform sampler2D depthTexture;
uniform mat4 projection;
uniform mat4 inverseProjection;
uniform vec3 samples[16];

// Size of the half sphere in world units
const float RADIUS = 5.0;
// Allowance for depth errors and the small creases between terrain triangles, growing with distance
const float BIAS = 0.05;
const float BIAS_PER_UNIT = 0.003;

// How dark fully hidden areas get
const float STRENGTH = 3.5;

// No occlusion beyond this distance, where it would only be noise
const float FADE_START = 150.0;
const float FADE_END = 250.0;

// Position seen from the camera, rebuilt from depth
vec3 viewPosition(vec2 coord) {
	// Read an exact depth pixel, a quarter pixel off the border between two, so rounding cannot pick either
	ivec2 pixel = ivec2(coord * vec2(textureSize(depthTexture, 0)) + 0.25);
	float depth = texelFetch(depthTexture, pixel, 0).r;
	vec4 ndc = vec4(coord * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
	vec4 position = inverseProjection * ndc;
	return position.xyz / position.w;
}

// Angle from a 4 x 4 pattern repeated over the screen, so a 4 x 4 blur cancels it out
float patternAngle(vec2 pixel) {
	int index = (int(pixel.x) % 4) * 4 + int(pixel.y) % 4;
	return float(index) / 16.0 * 6.2831853;
}

void main()
{
	// Sky has nothing to hide it
	if (texelFetch(depthTexture, ivec2(uv * vec2(textureSize(depthTexture, 0)) + 0.25), 0).r >= 1.0) {
		finalColor = vec3(1.0);
		return;
	}

	vec3 position = viewPosition(uv);

	// Surface direction from neighbouring pixels, using the closer one on each side so edges stay on their own surface
	vec2 texel = 1.0 / vec2(textureSize(depthTexture, 0));
	vec3 left = viewPosition(uv - vec2(texel.x, 0.0));
	vec3 right = viewPosition(uv + vec2(texel.x, 0.0));
	vec3 down = viewPosition(uv - vec2(0.0, texel.y));
	vec3 up = viewPosition(uv + vec2(0.0, texel.y));
	vec3 dx = abs(right.z - position.z) < abs(position.z - left.z) ? right - position : position - left;
	vec3 dy = abs(up.z - position.z) < abs(position.z - down.z) ? up - position : position - down;
	vec3 normal = normalize(cross(dx, dy));

	// Turn the half sphere to face along the normal, with a different spin for neighbouring pixels
	float angle = patternAngle(gl_FragCoord.xy);
	vec3 randomDirection = vec3(cos(angle), sin(angle), 0.0);
	vec3 tangent = normalize(randomDirection - normal * dot(randomDirection, normal));
	vec3 bitangent = cross(normal, tangent);
	mat3 rotation = mat3(tangent, bitangent, normal);

	float bias = BIAS + BIAS_PER_UNIT * -position.z;
	float occlusion = 0.0;
	for (int i = 0; i < 16; ++i) {
		// Point near the surface
		vec3 samplePosition = position + rotation * samples[i] * RADIUS;

		// Where it is on screen, and how far away the surface there is
		vec4 clip = projection * vec4(samplePosition, 1.0);
		vec2 sampleUV = clip.xy / clip.w * 0.5 + 0.5;
		float surfaceDepth = viewPosition(sampleUV).z;

		// Hidden if the surface there is in front of the point, ignoring things far in front
		float nearby = smoothstep(0.0, 1.0, RADIUS / abs(position.z - surfaceDepth));
		occlusion += (surfaceDepth >= samplePosition.z + bias ? 1.0 : 0.0) * nearby;
	}

	float ao = pow(1.0 - occlusion / 16.0, STRENGTH);
	ao = mix(ao, 1.0, smoothstep(FADE_START, FADE_END, -position.z));
	finalColor = vec3(ao);
}

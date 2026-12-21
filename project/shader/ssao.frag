in vec2 uv;

out float finalOcclusion;

// Same as in ssao.cpp
const int SAMPLES = 16;
uniform vec3 samples[SAMPLES];

// Size of the half sphere in world units
const float RADIUS = 5.0;

// Ignore depth errors and small creases, growing with distance
const float BIAS = 0.05;
const float BIAS_PER_UNIT = 0.003;

// How dark fully hidden areas get
const float STRENGTH = 4.5;

// No occlusion beyond this distance, where it would only be noise
const float FADE_START = 150.0;
const float FADE_END = 250.0;

// Position seen from the camera, rebuilt from depth
vec3 viewPosition(vec2 coord) {
	float distance = viewDistance(coord);
	vec2 screen = coord * 2.0 - 1.0;
	return vec3(screen * distance / vec2(projection[0][0], projection[1][1]), -distance);
}

// Angle from a repeating 4 x 4 pattern, cancelled by the 4 x 4 blur
float patternAngle(ivec2 pixel) {
	int index = (pixel.x % 4) * 4 + pixel.y % 4;
	return float(index) / 16.0 * 6.2831853;
}

void main() {
	vec3 position = viewPosition(uv);

	// Also skips the sky
	float fade = smoothstep(FADE_START, FADE_END, -position.z);
	if (fade == 1.0) {
		finalOcclusion = 1.0;
		return;
	}

	// Normal from the closer neighbour on each side, so edges stay on their own surface
	vec2 texel = 1.0 / vec2(textureSize(depthTexture, 0));
	vec3 left = viewPosition(uv - vec2(texel.x, 0.0));
	vec3 right = viewPosition(uv + vec2(texel.x, 0.0));
	vec3 down = viewPosition(uv - vec2(0.0, texel.y));
	vec3 up = viewPosition(uv + vec2(0.0, texel.y));
	vec3 dx = abs(right.z - position.z) < abs(position.z - left.z) ? right - position : position - left;
	vec3 dy = abs(up.z - position.z) < abs(position.z - down.z) ? up - position : position - down;
	vec3 normal = normalize(cross(dx, dy));

	// Turn the half sphere along the normal, with a different spin per pixel
	float angle = patternAngle(ivec2(gl_FragCoord.xy));
	vec3 spin = vec3(cos(angle), sin(angle), 0.0);
	vec3 tangent = normalize(spin - normal * dot(spin, normal));
	mat3 rotation = mat3(tangent, cross(normal, tangent), normal);

	float bias = BIAS + BIAS_PER_UNIT * -position.z;
	float occlusion = 0.0;
	for (int i = 0; i < SAMPLES; ++i) {
		// Point near the surface, and where it is on screen
		vec3 point = position + rotation * samples[i] * RADIUS;
		vec4 clip = projection * vec4(point, 1.0);
		float surface = viewDistance(clip.xy / clip.w * 0.5 + 0.5);

		// Hidden if the surface there is in front of the point
		if (surface < -point.z - bias) {
			// Count less the further in front it is, so hovering objects don't darken the ground too much
			float gap = -position.z - surface;
			occlusion += clamp(1.0 - gap / RADIUS, 0.0, 1.0);
		}
	}

	float light = pow(1.0 - occlusion / float(SAMPLES), STRENGTH);
	finalOcclusion = mix(light, 1.0, fade);
}

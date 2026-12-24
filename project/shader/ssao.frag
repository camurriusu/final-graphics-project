in vec2 uv;

out float finalOcclusion;

// Same as in ssao.cpp
const int SAMPLES = 16;
uniform vec3 samples[SAMPLES];

// Size of the half sphere in world units
uniform float radius;

// Ignore depth errors and small creases, growing with distance
uniform float bias;
uniform float biasPerUnit;

// How dark fully hidden areas get
uniform float strength;

// No occlusion beyond this distance, where it would only be noise
uniform float fadeStart;
uniform float fadeEnd;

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
	float fade = smoothstep(fadeStart, max(fadeEnd, fadeStart + 0.01), -position.z);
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

	// At the right and top edges the next pixel is outside the screen, so use the other side
	bvec2 inside = lessThan(uv, 1.0 - 1.5 * texel);
	vec3 dx = inside.x && abs(right.z - position.z) < abs(position.z - left.z) ? right - position : position - left;
	vec3 dy = inside.y && abs(up.z - position.z) < abs(position.z - down.z) ? up - position : position - down;
	vec3 normal = normalize(cross(dx, dy));

	// Turn the half sphere along the normal, with a different spin per pixel
	float angle = patternAngle(ivec2(gl_FragCoord.xy));
	vec3 spin = vec3(cos(angle), sin(angle), 0.0);
	vec3 tangent = normalize(spin - normal * dot(spin, normal));
	mat3 rotation = mat3(tangent, cross(normal, tangent), normal);

	float depthBias = bias + biasPerUnit * -position.z;
	float occlusion = 0.0;
	float count = 0.0;
	for (int i = 0; i < SAMPLES; ++i) {
		// Point near the surface, and where it is on screen
		vec3 point = position + rotation * samples[i] * radius;
		vec4 clip = projection * vec4(point, 1.0);
		vec2 coord = clip.xy / clip.w * 0.5 + 0.5;

		// Nothing is known outside the screen
		if (coord != clamp(coord, 0.0, 1.0))
			continue;
		count += 1.0;
		float surface = viewDistance(coord);

		// Hidden if the surface there is in front of the point
		if (surface < -point.z - depthBias) {
			// Count less the further in front it is, so hovering objects don't darken the ground too much
			float gap = -position.z - surface;
			occlusion += clamp(1.0 - gap / radius, 0.0, 1.0);
		}
	}

	float light = pow(1.0 - occlusion / max(count, 1.0), strength);
	finalOcclusion = mix(light, 1.0, fade);
}

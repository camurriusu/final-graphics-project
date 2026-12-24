in vec2 uv;

// 0 in shadow, 1 in sunlight
out float sunlight;

uniform sampler2D depthTexture;
uniform mat4 screenToWorld;

// Radius of the sun, seen from 1 unit away
uniform float sunSize;
uniform float raysPerPixel;

void main() {
	float depth = texelFetch(depthTexture, ivec2(gl_FragCoord.xy), 0).r;

	// Sky
	if (depth == 1.0) {
		sunlight = 1.0;
		return;
	}

	// Position in the world, rebuilt from depth
	vec4 position = screenToWorld * vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
	vec3 origin = position.xyz / position.w;
	float travelled = distance(cameraPosition, origin);

	// Start a little away from the surface, more at a distance where depth is less exact
	origin += sunDirection * (0.05 + 0.002 * travelled);

	// Directions across the sun
	vec3 side = normalize(cross(sunDirection, vec3(0.0, 1.0, 0.0)));
	vec3 upwards = cross(side, sunDirection);

	// Each pixel of a 4 x 4 pattern aims at other points of the sun, the blur then adds them up
	ivec2 pixel = ivec2(gl_FragCoord.xy) % 4;
	int rays = int(raysPerPixel);
	sunlight = 0.0;
	for (int i = 0; i < rays; ++i) {
		// Points on a spiral cover the sun evenly
		float point = float(pixel.x * 4 + pixel.y + i * 16);
		float angle = point * 2.4;
		float radius = sqrt((point + 0.5) / float(rays * 16)) * sunSize;
		vec3 direction = normalize(sunDirection + (side * cos(angle) + upwards * sin(angle)) * radius);

		if (!isBlocked(origin, direction, travelled))
			sunlight += 1.0 / float(rays);
	}
}

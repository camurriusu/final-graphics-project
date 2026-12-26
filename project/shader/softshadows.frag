in vec2 uv;

// 0 in shadow, 1 in sunlight
out float sunlight;

uniform sampler2D depthTexture;
uniform mat4 projection;
uniform mat4 view;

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

	// Position seen from the camera, rebuilt from depth
	float forward = projection[3][2] / (depth * 2.0 - 1.0 + projection[2][2]);
	vec2 screen = uv * 2.0 - 1.0;
	vec3 position = vec3(screen * forward / vec2(projection[0][0], projection[1][1]), -forward);

	// Turn it into the world, the inverse of the whole camera matrix is too inexact and made shadows flicker
	vec3 origin = cameraPosition + transpose(mat3(view)) * position;
	float travelled = distance(cameraPosition, origin);

	// Start a little away from the surface, more at a distance where depth is less exact
	// Following the normal too keeps surfaces the sun only grazes from flickering
	vec3 normal = normalize(cross(dFdx(origin), dFdy(origin)));
	origin += (sunDirection + normal) * (0.05 + 0.002 * travelled);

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

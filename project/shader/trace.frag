// Ray tracing, put after common.frag by LoadShadersFromFile

// Terrain around the camera, repeats so it can follow the camera
uniform sampler2D heightMap;
uniform float hillHeight;

// Triangles, positions of models and the boxes around them, see raytracer.cpp
uniform sampler2D modelData;
uniform sampler2D sceneData;
uniform int sceneRoot;
uniform int firstFlame;
uniform float flameBrightness;

// Terrain
uniform float iceHeight;
uniform float rockSteepness;
uniform float rockEdgeWidth;
uniform float edgeRoughness;
uniform float tileSize;
uniform float rockBrightness;
uniform float snowBrightness;
uniform float gravelBrightness;
uniform float rockPatchSize;
uniform float snowPatchSize;
uniform float shoreHeight;
uniform float boulderBrightness;

// Layers are 5 terrain textures, rock height, 5 boulders, tower, drone, X-wing and flames
uniform sampler2DArray colorTextures;
const int ROCK_HEIGHT_LAYER = 5;
const int FIRST_BOULDER_LAYER = 6;
const int TOWER_LAYER = 11;

const int DATA_WIDTH = 1024;
const float CELL_SIZE = 2.0;
const float MISS = 1e9;

// Angle covered by one pixel, for picking the mipmap
const float PIXEL_ANGLE = 0.001;

// Stop at the first model hit, shadows don't need the closest one
bool anyHit = false;

// Closest thing hit so far
struct Hit {
	float distance;
	int instance;			// -1 for terrain
	int triangle;
	vec2 corners;			// Weights of the second and third corner
};

vec4 readData(sampler2D data, int i) {
	return texelFetch(data, ivec2(i % DATA_WIDTH, i / DATA_WIDTH), 0);
}

// ---- Terrain ----

float terrainHeight(vec2 p) {
	return texture(heightMap, (p / CELL_SIZE + 0.5) / textureSize(heightMap, 0)).r * hillHeight;
}

// Walk along the ray until it is under the ground
float traceTerrain(vec3 origin, vec3 direction, float furthest) {
	float before = 0.0;
	float t = 0.05;
	for (int i = 0; i < 200 && t < furthest; ++i) {
		vec3 p = origin + direction * t;

		// Above all hills
		if (p.y > max(hillHeight, 0.0) && direction.y >= 0.0)
			return MISS;

		float gap = p.y - terrainHeight(p.xz);
		if (gap < 0.0) {
			// Halve the last step to find the surface
			for (int j = 0; j < 8; ++j) {
				float middle = (before + t) / 2.0;
				p = origin + direction * middle;
				if (p.y < terrainHeight(p.xz))
					t = middle;
				else
					before = middle;
			}
			return t;
		}

		// Bigger steps high above the ground and far away
		before = t;
		t += max(gap * 0.4, 0.2 + 0.01 * t);
	}
	return MISS;
}

// ---- Models ----

// Whether a ray goes through a box before the closest hit
bool hitsBox(vec3 lowest, vec3 highest, vec3 origin, vec3 inverse, float closest) {
	vec3 a = (lowest - origin) * inverse;
	vec3 b = (highest - origin) * inverse;
	vec3 enter = min(a, b);
	vec3 leave = max(a, b);
	return max(max(enter.x, enter.y), max(enter.z, 0.0)) <= min(min(leave.x, leave.y), min(leave.z, closest));
}

// Moller-Trumbore ray and triangle test
void traceTriangle(int triangle, int instance, vec3 origin, vec3 direction, inout Hit hit) {
	vec3 a = readData(modelData, triangle).xyz;
	vec3 ab = readData(modelData, triangle + 1).xyz - a;
	vec3 ac = readData(modelData, triangle + 2).xyz - a;

	vec3 p = cross(direction, ac);
	float determinant = dot(ab, p);
	if (determinant == 0.0)
		return;

	vec3 toOrigin = origin - a;
	float u = dot(toOrigin, p) / determinant;
	vec3 q = cross(toOrigin, ab);
	float v = dot(direction, q) / determinant;
	float t = dot(ac, q) / determinant;
	if (u >= 0.0 && v >= 0.0 && u + v <= 1.0 && t > 0.0 && t < hit.distance)
		hit = Hit(t, instance, triangle, vec2(u, v));
}

// Move a ray into the space of a model, distances stay the same
void moveRay(int instance, inout vec3 origin, inout vec3 direction) {
	vec4 row0 = readData(sceneData, instance);
	vec4 row1 = readData(sceneData, instance + 1);
	vec4 row2 = readData(sceneData, instance + 2);
	origin = vec3(dot(row0, vec4(origin, 1.0)), dot(row1, vec4(origin, 1.0)), dot(row2, vec4(origin, 1.0)));
	direction = vec3(dot(row0.xyz, direction), dot(row1.xyz, direction), dot(row2.xyz, direction));
}

// Go through the boxes of one model, skipping everything in boxes the ray misses
void traceModel(int instance, vec3 origin, vec3 direction, inout Hit hit) {
	moveRay(instance, origin, direction);
	vec3 inverse = 1.0 / direction;

	int stack[24];
	stack[0] = int(readData(sceneData, instance + 3).x);
	int size = 1;
	while (size > 0 && !(anyHit && hit.instance != -1)) {
		int node = stack[--size];
		vec4 lowest = readData(modelData, node);
		vec4 highest = readData(modelData, node + 1);
		if (!hitsBox(lowest.xyz, highest.xyz, origin, inverse, hit.distance))
			continue;

		int first = int(lowest.w);
		int count = int(highest.w);
		if (count < 0) {
			// Closer half goes on top
			bool forwards = direction[-1 - count] > 0.0;
			stack[size++] = forwards ? first + 2 : first;
			stack[size++] = forwards ? first : first + 2;
		} else {
			for (int i = 0; i < count; ++i)
				traceTriangle(first + i * 6, instance, origin, direction, hit);
		}
	}
}

// Same for the boxes around all models
void traceModels(vec3 origin, vec3 direction, inout Hit hit) {
	vec3 inverse = 1.0 / direction;
	int stack[24];
	stack[0] = sceneRoot;
	int size = 1;
	while (size > 0 && !(anyHit && hit.instance != -1)) {
		int node = stack[--size];
		vec4 lowest = readData(sceneData, node);
		vec4 highest = readData(sceneData, node + 1);
		if (!hitsBox(lowest.xyz, highest.xyz, origin, inverse, hit.distance))
			continue;

		int first = int(lowest.w);
		int count = int(highest.w);
		if (count < 0) {
			bool forwards = direction[-1 - count] > 0.0;
			stack[size++] = forwards ? first + 2 : first;
			stack[size++] = forwards ? first : first + 2;
		} else {
			traceModel(first, origin, direction, hit);
		}
	}
}

// Whether anything is between a point and the sun, travelled is the distance from the camera to the point
bool isBlocked(vec3 origin, vec3 direction, float travelled) {
	// Terrain is only loaded up to where fog is full
	float furthest = fogDistance + fogFade - travelled;

	// Raised a little, since the height map is slightly different from the triangles
	if (traceTerrain(origin + vec3(0.0, 0.2, 0.0), direction, furthest) < furthest)
		return true;

	anyHit = true;
	Hit hit = Hit(furthest, -1, 0, vec2(0.0));
	traceModels(origin, direction, hit);
	return hit.instance != -1;
}

// ---- Colours ----

// Texture that repeats after some distance, blurrier further away
vec3 layerColor(int layer, vec2 uv, float size, float distance) {
	float level = log2(distance * PIXEL_ANGLE * textureSize(colorTextures, 0).x / size);
	return textureLod(colorTextures, vec3(uv, layer), level).rgb;
}

// Terrain texture with tiles rotated and blended like in terrain.frag
vec3 groundColor(int layer, vec2 uv, float distance) {
	vec3 color = vec3(0.0);
	vec2 blend = smoothstep(0.2, 0.8, fract(uv));
	for (int i = 0; i < 4; ++i) {
		vec2 corner = vec2(i % 2, i / 2);
		vec2 weight = mix(1.0 - blend, blend, corner);
		if (weight.x * weight.y == 0.0)
			continue;

		float angle = random(floor(uv) + corner) * 2.0 * PI;
		mat2 rotation = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
		color += weight.x * weight.y * layerColor(layer, rotation * uv, tileSize, distance);
	}
	return color;
}

// Add a ground texture to the mix, skipping ones that can't be seen here
void addGround(int layer, vec2 uv, float distance, vec3 brightness, float amount, inout vec3 color) {
	if (amount > 0.0)
		color += amount * brightness * groundColor(layer, uv, distance);
}

// Same materials as terrain.frag, without the small details
vec3 terrainColor(vec3 position, out vec3 normal, float distance) {
	float left = terrainHeight(position.xz - vec2(CELL_SIZE, 0.0));
	float right = terrainHeight(position.xz + vec2(CELL_SIZE, 0.0));
	float back = terrainHeight(position.xz - vec2(0.0, CELL_SIZE));
	float front = terrainHeight(position.xz + vec2(0.0, CELL_SIZE));
	normal = normalize(vec3(left - right, 2.0 * CELL_SIZE, back - front));

	// The array is for colours, so undo its gamma to get the height
	vec2 uv = position.xz / tileSize;
	float rockHeight = pow(groundColor(ROCK_HEIGHT_LAYER, uv, distance).r, 1.0 / 2.2) - ROCK_AVERAGE_HEIGHT;

	float steepness = 1.0 - normal.y + rockHeight * edgeRoughness;
	float rock = smoothstep(rockSteepness - rockEdgeWidth * 0.5, rockSteepness + rockEdgeWidth * 0.5, steepness);
	float aboveIce = position.y - iceHeight + (noise(position.xz / SHORE_PATCH_SIZE) - 0.5) * 2.0 + rockHeight * 3.0;
	float gravel = (1.0 - rock) * (1.0 - smoothstep(shoreHeight - 0.3, shoreHeight + 0.3, aboveIce));
	float darkRock = smoothstep(0.4, 0.6, noise(position.xz / rockPatchSize));
	float snowFloor = smoothstep(0.3, 0.7, noise(position.xz / snowPatchSize));
	float snow = 1.0 - rock - gravel;

	vec3 color = vec3(0.0);
	addGround(0, uv, distance, vec3(rockBrightness), rock * (1.0 - darkRock), color);
	addGround(1, uv, distance, rockBrightness * DARK_ROCK_TINT, rock * darkRock, color);
	addGround(2, uv, distance, vec3(snowBrightness), snow * (1.0 - snowFloor), color);
	addGround(3, uv, distance, snowBrightness * SNOW_FLOOR_TINT, snow * snowFloor, color);
	addGround(4, uv, distance, vec3(gravelBrightness), gravel, color);
	return color;
}

// Blend a value stored for the three corners of a triangle
vec4 blendCorners(Hit hit, int first) {
	vec3 weights = vec3(1.0 - hit.corners.x - hit.corners.y, hit.corners);
	return weights.x * readData(modelData, hit.triangle + first)
		+ weights.y * readData(modelData, hit.triangle + first + 1)
		+ weights.z * readData(modelData, hit.triangle + first + 2);
}

vec3 modelColor(Hit hit, out vec3 normal, float distance) {
	// Normal, and second half of the texture coordinate
	vec4 blended = blendCorners(hit, 3);

	// Back to world space, multiplying by the transposed inverse
	normal = normalize(blended.x * readData(sceneData, hit.instance).xyz
		+ blended.y * readData(sceneData, hit.instance + 1).xyz
		+ blended.z * readData(sceneData, hit.instance + 2).xyz);

	vec4 info = readData(sceneData, hit.instance + 3);
	int layer = int(info.y);
	vec3 color = layerColor(layer, vec2(blendCorners(hit, 0).w, blended.w), info.z, distance);

	// Same as boulder.frag
	if (layer >= FIRST_BOULDER_LAYER && layer < TOWER_LAYER)
		color = vec3(dot(color, vec3(0.2126, 0.7152, 0.0722))) * boulderBrightness;

	// Snow on boulders and towers
	if (layer >= FIRST_BOULDER_LAYER && layer <= TOWER_LAYER)
		color = mix(color, layerColor(2, vec2(0.0), 1.0, MISS) * snowBrightness, smoothstep(0.88, 0.95, normal.y));
	return color;
}

// Light of all flames in front of the closest hit
vec3 flameLight(vec3 origin, vec3 direction, float closest) {
	vec4 lowest = readData(sceneData, firstFlame);
	vec4 highest = readData(sceneData, firstFlame + 1);
	if (!hitsBox(lowest.xyz, highest.xyz, origin, 1.0 / direction, closest))
		return vec3(0.0);

	vec3 light = vec3(0.0);
	for (int i = 0; i < int(lowest.w); ++i) {
		int flame = firstFlame + 2 + i * 4;
		vec3 flameOrigin = origin;
		vec3 flameDirection = direction;
		moveRay(flame, flameOrigin, flameDirection);

		vec4 info = readData(sceneData, flame + 3);
		for (int j = 0; j < int(info.z); ++j) {
			Hit hit = Hit(closest, -1, 0, vec2(0.0));
			traceTriangle(int(info.x) + j * 6, flame, flameOrigin, flameDirection, hit);
			if (hit.instance == -1)
				continue;

			// Same as flame.frag
			vec2 uv = vec2(blendCorners(hit, 0).w, blendCorners(hit, 3).w);
			float shape = textureLod(colorTextures, vec3(uv, info.y), 0.0).a;
			light += textureLod(colorTextures, vec3(uv, info.y + 1.0), 0.0).rgb * shape;
		}
	}

	// Rays go through both sides of a cone, but only one is drawn on the screen
	return light * flameBrightness / 2.0;
}

// Colour of whatever a ray hits, travelled is the distance from the camera to its origin
vec3 traceColor(vec3 origin, vec3 direction, float travelled) {
	// Everything further is hidden by fog
	float furthest = fogDistance + fogFade - travelled;

	Hit hit = Hit(traceTerrain(origin, direction, furthest), -1, 0, vec2(0.0));
	traceModels(origin, direction, hit);
	vec3 flames = flameLight(origin, direction, hit.distance);
	if (hit.distance > furthest)
		return skyColor(direction) + flames;

	float distance = travelled + hit.distance;
	vec3 position = origin + direction * hit.distance;
	vec3 normal;
	vec3 color = hit.instance == -1 ? terrainColor(position, normal, distance) : modelColor(hit, normal, distance);

	vec3 v = diffuseLight(color, normal, mapShadow(position, normal));
	return addFog(v, direction, distance) + flames;
}

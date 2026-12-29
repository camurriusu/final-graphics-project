#ifndef SETTINGS_H
#define SETTINGS_H

#include <glm/glm.hpp>

// Everything that can be changed in the menu, starting with the defaults.
// On and off are 1 and 0, so all of them have the same type
struct Settings {
	// Camera
	float fieldOfView = 45.0f;
	float cameraDistance = 14.0f;
	float exposure = 1.0f;
	float gamma = 2.2f;

	// Light, sun angles in degrees and taken from the skybox
	float sunHeight = 27.983f;
	float sunSide = 79.579f;
	glm::vec3 sunColor = glm::vec3(5.0f, 4.8f, 4.5f);
	glm::vec3 skyLight = glm::vec3(0.3f, 0.35f, 0.45f);
	float specularIntensity = 1.0f;
	float schlickFresnel = 1.0f;
	float smithGeometry = 1.0f;
	float flameBrightness = 2.0f;
	float boostFlameBrightness = 8.0f;

	// No fog until view distance, then it fades in
	float viewDistance = 800.0f;
	float fogLength = 200.0f;
	float fogColorHeight = 0.1f;

	// Shadows
	float shadows = 1.0f;
	float nearShadowSize = 4096.0f;
	float farShadowSize = 8192.0f;
	float droneShadowSize = 512.0f;
	float nearShadowRange = 150.0f;
	float droneShadowRange = 10.0f;
	float nearShadowBias = 0.0001f;
	float farShadowBias = 0.0002f;
	float maxBiasScale = 20.0f;
	float shadowBlur = 1.0f;
	float shadowRedrawDistance = 20.0f;

	// SSAO
	float ssao = 1.0f;
	float ssaoStrength = 4.5f;
	float ssaoRadius = 5.0f;
	float ssaoBias = 0.05f;
	float ssaoBiasPerUnit = 0.003f;
	float ssaoFadeStart = 150.0f;
	float ssaoFadeEnd = 250.0f;

	// Bloom
	float bloom = 1.0f;
	float bloomStrength = 1.0f;
	float bloomThreshold = 3.0f;
	float bloomPasses = 4.0f;

	// Ray tracing, sun radius in degrees
	float tracedReflections = 1.0f;
	float tracedShadows = 1.0f;
	float sunRadius = 0.3f;
	float shadowRays = 1.0f;

	// Terrain shape
	float hillWidth = 300.0f;
	float hillHeight = 150.0f;
	float octaves = 5.0f;
	float octaveStrength = 0.4f;
	float octaveScale = 2.0f;
	float valleyFlatness = 2.0f;
	float iceHeight = 10.0f;

	// Outdated chunks made again each frame, more is faster but makes frames slower
	float chunkRemakes = 4.0f;

	// Terrain surface
	float rockSteepness = 0.15f;
	float rockEdgeWidth = 0.04f;
	float rockEdgeRoughness = 0.3f;
	float terrainTileSize = 8.0f;
	float terrainBumps = 5.0f;
	float rockBrightness = 0.6f;
	float snowBrightness = 2.2f;
	float gravelBrightness = 1.7f;
	float rockPatchSize = 40.0f;
	float snowPatchSize = 20.0f;
	float shoreHeight = 1.0f;

	// Boulders
	float boulderGroups = 2.0f;
	float boulderGroupSize = 3.0f;
	float boulderGroupRadius = 15.0f;
	float boulderMinLength = 4.0f;
	float boulderMaxLength = 18.0f;
	float boulderMaxSlope = 0.5f;
	float boulderBrightness = 0.25f;
	float boulderBumps = 1.5f;

	// Towers
	float towerHeight = 75.0f;
	float towerDistance = 500.0f;
	float towerMaxSlope = 0.15f;

	// Degrees
	float towerMaxTilt = 4.0f;

	// Random places to try in each square before leaving it empty
	float towerTries = 60.0f;

	// Part of each square that towers can be in, the rest keeps them apart
	float towerSquarePart = 0.7f;

	// Half the width of the checked ground for each unit of height
	float towerBaseRadius = 0.5f;

	// X-wing, seconds between flights, how far ahead of the camera it passes, and height above the highest hill on its way
	float xwingLength = 25.0f;
	float xwingSpeed = 400.0f;
	float xwingMinWait = 60.0f;
	float xwingMaxWait = 180.0f;
	float xwingAhead = 400.0f;
	float xwingHillClearance = 30.0f;

	// Ice
	float iceTileSize = 24.0f;
	float iceBrightness = 0.4f;
	float frostBrightness = 0.9f;
	float frostPatchSize = 30.0f;
	float iceBumps = 0.05f;
	float frostBumps = 3.4f;
	float iceReflection = 0.018f;
	float iceSpecularIntensity = 1.0f;

	// Everything is hidden by fog from here
	float fogEnd() const { return viewDistance + fogLength; }
};

// One copy shared by all files
inline Settings settings;

#endif //SETTINGS_H

#version 330 core

in vec3 worldNormal;

out vec3 finalColor;

uniform vec3 sunDirection;
uniform vec3 sunIntensity;

const float PI = 3.14159265359;
const vec3 color = vec3(0.5);
const vec3 ambient = vec3(0.3, 0.35, 0.45);

void main()
{
	// Lighting
	vec3 n = normalize(worldNormal);
	vec3 l = normalize(sunDirection);
	float cosineRule = max(dot(n,l), 0.0);
	vec3 v = color * (ambient + cosineRule * sunIntensity / PI);

	// Tone mapping
	vec3 c = v / (1.0 + v);

	// Gamma correction
	finalColor = pow(c, vec3(1.0/2.2));
}

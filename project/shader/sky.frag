#version 330 core

// Add UV input to this fragment shader
in vec2 uv;

// Add the texture sampler
uniform sampler2D textureSampler;

out vec3 finalColor;

void main()
{
    // Texture lookup
    finalColor = texture(textureSampler, uv).rgb;
}

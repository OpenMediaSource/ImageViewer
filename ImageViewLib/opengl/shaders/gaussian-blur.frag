#version 330 core

in vec2 TexCoord;
out vec4 FragColor;

uniform sampler2D uTexture;
uniform vec2 uTexelSize;

const float kernel[9] = float[](
    0.0947416, 0.118318, 0.0947416,
    0.118318,  0.147761, 0.118318,
    0.0947416, 0.118318, 0.0947416
);

void main()
{
    vec2 offset[9] = vec2[](
        vec2(-1.0,  1.0), vec2(0.0,  1.0), vec2(1.0,  1.0),
        vec2(-1.0,  0.0), vec2(0.0,  0.0), vec2(1.0,  0.0),
        vec2(-1.0, -1.0), vec2(0.0, -1.0), vec2(1.0, -1.0)
    );

    vec3 color = vec3(0.0);
    for (int i = 0; i < 9; i++) {
        vec2 sampleCoord = TexCoord + offset[i] * uTexelSize;
        color += texture(uTexture, sampleCoord).rgb * kernel[i];
    }
    FragColor = vec4(color, 1.0);
}
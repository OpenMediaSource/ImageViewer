#version 330 core
uniform sampler2D uYtex;
uniform sampler2D uUVtex;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    float y = (texture(uYtex, uv).r * 255.0 - 16.0) / 219.0;
    vec2 vu = texture(uUVtex, uv).rg;
    float v = (vu.r * 255.0 - 128.0) / 224.0;
    float u = (vu.g * 255.0 - 128.0) / 224.0;
    float r = clamp(y + 1.402 * v, 0.0, 1.0);
    float g = clamp(y - 0.344 * u - 0.714 * v, 0.0, 1.0);
    float b = clamp(y + 1.772 * u, 0.0, 1.0);
    frag_col = vec4(r, g, b, 1.0);
}

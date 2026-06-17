#version 330 core
uniform sampler2D uYtex;
uniform sampler2D uUtex;
uniform sampler2D uVtex;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    float y = (texture(uYtex, uv).r * 65535.0 - 64.0) / 876.0;
    float u = (texture(uUtex, uv).r * 65535.0 - 512.0) / 896.0;
    float v = (texture(uVtex, uv).r * 65535.0 - 512.0) / 896.0;
    float r = clamp(y + 1.402 * v, 0.0, 1.0);
    float g = clamp(y - 0.344 * u - 0.714 * v, 0.0, 1.0);
    float b = clamp(y + 1.772 * u, 0.0, 1.0);
    frag_col = vec4(r, g, b, 1.0);
}

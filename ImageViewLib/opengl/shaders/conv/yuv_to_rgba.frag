#version 330 core
uniform sampler2D display;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    vec3 yuv = texture(display, uv).rgb;
    // BT.601 limited range
    float y = (yuv.r * 255.0 - 16.0) / 219.0;
    float u = (yuv.g * 255.0 - 128.0) / 224.0;
    float v = (yuv.b * 255.0 - 128.0) / 224.0;
    float r = clamp(y + 1.402 * v, 0.0, 1.0);
    float g = clamp(y - 0.344 * u - 0.714 * v, 0.0, 1.0);
    float b = clamp(y + 1.772 * u, 0.0, 1.0);
    frag_col = vec4(r, g, b, 1.0);
}

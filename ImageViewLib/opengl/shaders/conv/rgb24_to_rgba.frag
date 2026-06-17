#version 330 core
uniform sampler2D display;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // RGB24 / RGBA / RGBX -> RGBA passthrough (force alpha=1 for X variants)
    frag_col = vec4(texture(display, uv).rgb, 1.0);
}

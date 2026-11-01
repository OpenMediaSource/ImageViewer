#version 330 core
uniform sampler2D display;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // P010 stores 10-bit BT.601 limited-range samples left-shifted by six
    // bits in a 16-bit container.  The framebuffer is RGBA16, so the write is
    // normalised by 65535 and the readback yields the shifted 16-bit word.
    vec3 rgb = texture(display, uv).rgb;
    float y = 64.0 + 876.0 * (0.299 * rgb.r + 0.587 * rgb.g + 0.114 * rgb.b);
    float stored = clamp(y, 0.0, 1023.0) * 64.0;
    frag_col = vec4(stored / 65535.0, 0.0, 0.0, 1.0);
}

#version 330 core
uniform sampler2D display;
uniform vec3 uYuvYc = vec3(0.299, 0.587, 0.114); // luma weights, BT.601 default
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // P010 stores 10-bit limited-range samples left-shifted by six
    // bits in a 16-bit container.  The framebuffer is RGBA16, so the write is
    // normalised by 65535 and the readback yields the shifted 16-bit word.
    // Luma weights are injected per color matrix (see imagecolormatrix.h).
    vec3 rgb = texture(display, uv).rgb;
    float y = 64.0 + 876.0 * dot(rgb, uYuvYc);
    float stored = clamp(y, 0.0, 1023.0) * 64.0;
    frag_col = vec4(stored / 65535.0, 0.0, 0.0, 1.0);
}

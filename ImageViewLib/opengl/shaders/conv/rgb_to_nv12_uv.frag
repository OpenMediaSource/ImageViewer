#version 330 core
uniform sampler2D display;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // Half-resolution pass: bilinear sampling at the 2x2 block centre gives
    // the chroma average.  R = U, G = V, matching the interleaved NV12 plane.
    vec3 rgb = texture(display, uv).rgb;
    float u = 128.0 + 224.0 * (-0.168736 * rgb.r - 0.331264 * rgb.g + 0.5 * rgb.b);
    float v = 128.0 + 224.0 * (0.5 * rgb.r - 0.418688 * rgb.g - 0.081312 * rgb.b);
    frag_col = vec4(clamp(u, 0.0, 255.0) / 255.0,
                    clamp(v, 0.0, 255.0) / 255.0, 0.0, 1.0);
}

#version 330 core
uniform sampler2D display;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // P010 chroma pass: half resolution, U in R and V in G, each 10-bit
    // sample left-shifted by six bits in its 16-bit container.
    vec3 rgb = texture(display, uv).rgb;
    float u = 512.0 + 896.0 * (-0.168736 * rgb.r - 0.331264 * rgb.g + 0.5 * rgb.b);
    float v = 512.0 + 896.0 * (0.5 * rgb.r - 0.418688 * rgb.g - 0.081312 * rgb.b);
    frag_col = vec4(clamp(u, 0.0, 1023.0) * 64.0 / 65535.0,
                    clamp(v, 0.0, 1023.0) * 64.0 / 65535.0, 0.0, 1.0);
}

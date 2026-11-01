#version 330 core
uniform sampler2D display;
uniform vec3 uYuvUc = vec3(-0.168736, -0.331264, 0.5); // Cb weights, BT.601 default
uniform vec3 uYuvVc = vec3(0.5, -0.418688, -0.081312); // Cr weights, injected per color matrix
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // P010 chroma pass: half resolution, U in R and V in G, each 10-bit
    // sample left-shifted by six bits in its 16-bit container.
    vec3 rgb = texture(display, uv).rgb;
    float u = 512.0 + 896.0 * dot(rgb, uYuvUc);
    float v = 512.0 + 896.0 * dot(rgb, uYuvVc);
    frag_col = vec4(clamp(u, 0.0, 1023.0) * 64.0 / 65535.0,
                    clamp(v, 0.0, 1023.0) * 64.0 / 65535.0, 0.0, 1.0);
}

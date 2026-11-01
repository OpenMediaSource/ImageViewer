#version 330 core
uniform sampler2D display;
uniform vec3 uYuvUc = vec3(-0.168736, -0.331264, 0.5); // Cb weights, BT.601 default
uniform vec3 uYuvVc = vec3(0.5, -0.418688, -0.081312); // Cr weights, injected per color matrix
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // Half-resolution pass: bilinear sampling at the 2x2 block centre gives
    // the chroma average.  R = U, G = V, matching the interleaved NV12 plane.
    vec3 rgb = texture(display, uv).rgb;
    float u = 128.0 + 224.0 * dot(rgb, uYuvUc);
    float v = 128.0 + 224.0 * dot(rgb, uYuvVc);
    frag_col = vec4(clamp(u, 0.0, 255.0) / 255.0,
                    clamp(v, 0.0, 255.0) / 255.0, 0.0, 1.0);
}

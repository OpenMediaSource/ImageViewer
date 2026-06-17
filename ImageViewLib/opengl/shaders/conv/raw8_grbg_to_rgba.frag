#version 330 core
uniform sampler2D display;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    ivec2 coord = ivec2(gl_FragCoord.xy);
    // GRBG Bayer pattern:
    // G R G R ...
    // B G B G ...
    bool even_row = (coord.y % 2) == 0;
    bool even_col = (coord.x % 2) == 0;
    float center = texelFetch(display, coord, 0).r;
    float r, g, b;
    if (even_row && even_col) {
        // Green pixel (top-left of 2x2): G at center
        g = center;
        float r1 = texelFetch(display, coord + ivec2(1, 0), 0).r;
        float r2 = texelFetch(display, coord + ivec2(0, 1), 0).r;
        r = (r1 + r2) * 0.5;
        float b1 = texelFetch(display, coord + ivec2(-1, 1), 0).r;
        float b2 = texelFetch(display, coord + ivec2(1, -1), 0).r;
        b = (b1 + b2) * 0.5;
    } else if (even_row && !even_col) {
        // Red pixel
        r = center;
        float g1 = texelFetch(display, coord + ivec2(-1, 0), 0).r;
        float g2 = texelFetch(display, coord + ivec2(1, 0), 0).r;
        float g3 = texelFetch(display, coord + ivec2(0, -1), 0).r;
        float g4 = texelFetch(display, coord + ivec2(0, 1), 0).r;
        g = (g1 + g2 + g3 + g4) * 0.25;
        float b1 = texelFetch(display, coord + ivec2(-1, -1), 0).r;
        float b2 = texelFetch(display, coord + ivec2(1, -1), 0).r;
        float b3 = texelFetch(display, coord + ivec2(-1, 1), 0).r;
        float b4 = texelFetch(display, coord + ivec2(1, 1), 0).r;
        b = (b1 + b2 + b3 + b4) * 0.25;
    } else if (!even_row && even_col) {
        // Blue pixel
        b = center;
        float g1 = texelFetch(display, coord + ivec2(-1, 0), 0).r;
        float g2 = texelFetch(display, coord + ivec2(1, 0), 0).r;
        float g3 = texelFetch(display, coord + ivec2(0, -1), 0).r;
        float g4 = texelFetch(display, coord + ivec2(0, 1), 0).r;
        g = (g1 + g2 + g3 + g4) * 0.25;
        float r1 = texelFetch(display, coord + ivec2(-1, -1), 0).r;
        float r2 = texelFetch(display, coord + ivec2(1, -1), 0).r;
        float r3 = texelFetch(display, coord + ivec2(-1, 1), 0).r;
        float r4 = texelFetch(display, coord + ivec2(1, 1), 0).r;
        r = (r1 + r2 + r3 + r4) * 0.25;
    } else {
        // Green pixel (bottom-right of 2x2)
        g = center;
        float r1 = texelFetch(display, coord + ivec2(-1, 0), 0).r;
        float r2 = texelFetch(display, coord + ivec2(0, -1), 0).r;
        r = (r1 + r2) * 0.5;
        float b1 = texelFetch(display, coord + ivec2(1, 0), 0).r;
        float b2 = texelFetch(display, coord + ivec2(0, 1), 0).r;
        b = (b1 + b2) * 0.5;
    }
    frag_col = vec4(r, g, b, 1.0);
}

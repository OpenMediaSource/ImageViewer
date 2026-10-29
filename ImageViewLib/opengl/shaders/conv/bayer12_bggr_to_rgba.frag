#version 330 core
uniform sampler2D display;
layout(location=0) out vec4 frag_col;

// Bayer pattern: BGGR (12-bit, right-aligned in 16-bit container)
// B G B G ...
// G R G R ...
const bool RED_ROW_EVEN = false;
const bool RED_COL_EVEN = false;
const float SCALE = 65535.0 / 4095.0;

float rawAt(ivec2 c) {
    ivec2 hi = textureSize(display, 0) - ivec2(1);
    return texelFetch(display, clamp(c, ivec2(0), hi), 0).r * SCALE;
}

void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    bool even_row = (p.y % 2) == 0;
    bool even_col = (p.x % 2) == 0;
    bool is_red = (even_row == RED_ROW_EVEN) && (even_col == RED_COL_EVEN);
    bool is_blue = (even_row != RED_ROW_EVEN) && (even_col != RED_COL_EVEN);

    float center = rawAt(p);
    vec3 rgb;
    if (is_red) {
        float g = (rawAt(p + ivec2(-1, 0)) + rawAt(p + ivec2(1, 0)) +
                   rawAt(p + ivec2(0, -1)) + rawAt(p + ivec2(0, 1))) * 0.25;
        float b = (rawAt(p + ivec2(-1, -1)) + rawAt(p + ivec2(1, -1)) +
                   rawAt(p + ivec2(-1, 1)) + rawAt(p + ivec2(1, 1))) * 0.25;
        rgb = vec3(center, g, b);
    } else if (is_blue) {
        float g = (rawAt(p + ivec2(-1, 0)) + rawAt(p + ivec2(1, 0)) +
                   rawAt(p + ivec2(0, -1)) + rawAt(p + ivec2(0, 1))) * 0.25;
        float r = (rawAt(p + ivec2(-1, -1)) + rawAt(p + ivec2(1, -1)) +
                   rawAt(p + ivec2(-1, 1)) + rawAt(p + ivec2(1, 1))) * 0.25;
        rgb = vec3(r, g, center);
    } else {
        float r, b;
        if (even_row == RED_ROW_EVEN) {
            r = (rawAt(p + ivec2(-1, 0)) + rawAt(p + ivec2(1, 0))) * 0.5;
            b = (rawAt(p + ivec2(0, -1)) + rawAt(p + ivec2(0, 1))) * 0.5;
        } else {
            r = (rawAt(p + ivec2(0, -1)) + rawAt(p + ivec2(0, 1))) * 0.5;
            b = (rawAt(p + ivec2(-1, 0)) + rawAt(p + ivec2(1, 0))) * 0.5;
        }
        rgb = vec3(r, center, b);
    }
    frag_col = vec4(rgb, 1.0);
}

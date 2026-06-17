#version 330 core
uniform usampler2D display;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    ivec2 coord = ivec2(gl_FragCoord.xy);
    uvec2 texel = texelFetch(display, coord, 0).rg;
    uint lo = texel.r; // byte 0
    uint hi = texel.g; // byte 1
    // RGB565 little-endian: byte0 = G2 G1 G0 B4 B3 B2 B1 B0, byte1 = R4 R3 R2 G3 G2 G1
    uint r5 = (hi >> 3u) & 0x1Fu;
    uint g6 = ((hi & 0x07u) << 3u) | ((lo >> 5u) & 0x07u);
    uint b5 = lo & 0x1Fu;
    float r = float(r5) / 31.0;
    float g = float(g6) / 63.0;
    float b = float(b5) / 31.0;
    frag_col = vec4(r, g, b, 1.0);
}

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
    // ARGB4 little-endian: byte0 = A3 A2 A1 A0 R3 R2 R1 R0, byte1 = B3 B2 B1 B0 G3 G2 G1 G0
    uint ta = lo & 0x0Fu;
    uint tr = (lo >> 4u) & 0x0Fu;
    uint tg = hi & 0x0Fu;
    uint tb = (hi >> 4u) & 0x0Fu;
    float r = float(tr) / 15.0;
    float g = float(tg) / 15.0;
    float b = float(tb) / 15.0;
    float a = float(ta) / 15.0;
    frag_col = vec4(r, g, b, a);
}

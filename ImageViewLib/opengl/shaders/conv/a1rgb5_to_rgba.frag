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
    // A1RGB5 little-endian: byte0 = X X X A R4 R3 R2 R1, byte1 = B4 B3 B2 G4 G3 G2 G1 G0
    // Wait - re-derive from CPU code:
    // f = byte0, s = byte1
    // ta = f & 0x01  (bit 0 = alpha)
    // tr = (f & 0x3e) >> 1  (bits 1-5 = red, 5 bits)
    // tg = ((f & 0xc0) >> 6) + ((s & 0x07) << 2)  (bits 6-7 of f + bits 0-2 of s = green, 5 bits)
    // tb = (s & 0xf8) >> 3  (bits 3-7 of s = blue, 5 bits)
    uint ta = lo & 0x01u;
    uint tr = (lo >> 1u) & 0x1Fu;
    uint tg = ((lo >> 6u) & 0x03u) | ((hi & 0x07u) << 2u);
    uint tb = (hi >> 3u) & 0x1Fu;
    float r = float(tr) / 31.0;
    float g = float(tg) / 31.0;
    float b = float(tb) / 31.0;
    float a = ta == 0u ? 0.0 : 1.0;
    frag_col = vec4(r, g, b, a);
}

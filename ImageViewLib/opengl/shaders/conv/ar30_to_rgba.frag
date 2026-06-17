#version 330 core
uniform usampler2D display;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    ivec2 coord = ivec2(gl_FragCoord.xy);
    uvec4 texel = texelFetch(display, coord, 0);
    // AR30 little-endian 32-bit: B[9:0] | G[9:0] | R[9:0] | A[1:0]
    // byte0 = B[7:0], byte1 = B[9:8]|G[5:0], byte2 = G[9:6]|R[3:0], byte3 = R[9:4]|A[1:0]
    uint b = texel.r | ((texel.g & 0x03u) << 8u);
    uint g = ((texel.g >> 2u) & 0x0Fu) | ((texel.b & 0x0Fu) << 4u);
    uint r = ((texel.b >> 4u) & 0x03u) | ((texel.a & 0x3Fu) << 2u);
    uint a = texel.a >> 6u;
    frag_col = vec4(float(r) / 1023.0, float(g) / 1023.0, float(b) / 1023.0, float(a) / 3.0);
}

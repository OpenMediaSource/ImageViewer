#version 330 core
uniform usampler2D display;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
uniform vec3 uYuvKr = vec3(1.0, 0.0, 1.402); // R = dot(vec3(Y,U,V), uYuvKr), BT.601 default
uniform vec3 uYuvKg = vec3(1.0, -0.344, -0.714); // coefficients injected per color matrix
uniform vec3 uYuvKb = vec3(1.0, 1.772, 0.0); // (see imagecolormatrix.h)
void main() {
    ivec2 coord = ivec2(gl_FragCoord.xy);
    uvec4 texel = texelFetch(display, coord, 0);
    // Y410 32-bit: U[9:0] | Y[9:0] | V[9:0] | A[1:0]
    // byte0 = U[7:0], byte1 = U[9:8]|Y[5:0], byte2 = Y[9:6]|V[3:0], byte3 = V[9:4]|A[1:0]
    uint u = texel.r | ((texel.g & 0x03u) << 8u);
    uint y = ((texel.g >> 2u) & 0x0Fu) | ((texel.b & 0x0Fu) << 4u);
    uint v = ((texel.b >> 4u) & 0x03u) | ((texel.a & 0x3Fu) << 2u);
    uint a = texel.a >> 6u;
    float yf = (float(y) - 16.0) / 219.0;
    float uf = (float(u) - 128.0) / 224.0;
    float vf = (float(v) - 128.0) / 224.0;
    float r = clamp(dot(vec3(yf, uf, vf), uYuvKr), 0.0, 1.0);
    float g = clamp(dot(vec3(yf, uf, vf), uYuvKg), 0.0, 1.0);
    float b = clamp(dot(vec3(yf, uf, vf), uYuvKb), 0.0, 1.0);
    frag_col = vec4(r, g, b, float(a) / 3.0);
}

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
    // VYUY: 2 pixels per 4 bytes, uploaded as GL_RGBA8UI (width/2 x height)
    // Memory: V Y0 U Y1  =>  texel = (V, Y0, U, Y1)
    uvec4 texel = texelFetch(display, ivec2(coord.x / 2, coord.y), 0);
    uint y = (coord.x % 2 == 0) ? texel.g : texel.a;
    uint u = texel.b;
    uint v = texel.r;
    float yf = (float(y) - 16.0) / 219.0;
    float uf = (float(u) - 128.0) / 224.0;
    float vf = (float(v) - 128.0) / 224.0;
    float r = clamp(dot(vec3(yf, uf, vf), uYuvKr), 0.0, 1.0);
    float g = clamp(dot(vec3(yf, uf, vf), uYuvKg), 0.0, 1.0);
    float b = clamp(dot(vec3(yf, uf, vf), uYuvKb), 0.0, 1.0);
    frag_col = vec4(r, g, b, 1.0);
}

#version 330 core
uniform usampler2D display;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    ivec2 coord = ivec2(gl_FragCoord.xy);
    uvec4 texel = texelFetch(display, coord, 0);
    // ARGB64 memory order: A R G B (16-bit each, little-endian)
    // GL_RGBA16UI: .r=A, .g=R, .b=G, .a=B
    float r = float(texel.g) / 65535.0;
    float g = float(texel.b) / 65535.0;
    float b = float(texel.a) / 65535.0;
    float a = float(texel.r) / 65535.0;
    frag_col = vec4(r, g, b, a);
}

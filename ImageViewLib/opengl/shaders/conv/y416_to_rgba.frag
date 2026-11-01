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
    // Y416 memory order: A Y U V (16-bit each, little-endian)
    // GL_RGBA16UI: .r=A, .g=Y, .b=U, .a=V
    float y = (float(texel.g) - 16.0) / 219.0;
    float u = (float(texel.b) - 128.0) / 224.0;
    float v = (float(texel.a) - 128.0) / 224.0;
    float r = clamp(dot(vec3(y, u, v), uYuvKr), 0.0, 1.0);
    float g = clamp(dot(vec3(y, u, v), uYuvKg), 0.0, 1.0);
    float b = clamp(dot(vec3(y, u, v), uYuvKb), 0.0, 1.0);
    frag_col = vec4(r, g, b, float(texel.r) / 65535.0);
}

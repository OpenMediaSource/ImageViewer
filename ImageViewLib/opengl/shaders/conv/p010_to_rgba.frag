#version 330 core
uniform sampler2D uYtex;
uniform sampler2D uUVtex;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
uniform vec3 uYuvKr = vec3(1.0, 0.0, 1.402); // R = dot(vec3(Y,U,V), uYuvKr), BT.601 default
uniform vec3 uYuvKg = vec3(1.0, -0.344, -0.714); // coefficients injected per color matrix
uniform vec3 uYuvKb = vec3(1.0, 1.772, 0.0); // (see imagecolormatrix.h)
void main() {
    // P010: 10-bit Y + interleaved UV, each sample stored left-shifted by 6
    // in a 16-bit container (high 10 bits used). GL_R16/GL_RG16 normalize the
    // raw 16-bit value to [0,1], so texel*65535 == sample10<<6, i.e. the actual
    // 10-bit code is (texel*65535)/64 == texel*1023.984375.
    float y10 = texture(uYtex, uv).r * 65535.0 / 64.0;
    vec2 uv16 = texture(uUVtex, uv).rg * 65535.0 / 64.0;
    float y = (y10 - 64.0) / 876.0;
    float u = (uv16.r - 512.0) / 896.0;
    float v = (uv16.g - 512.0) / 896.0;
    float r = clamp(dot(vec3(y, u, v), uYuvKr), 0.0, 1.0);
    float g = clamp(dot(vec3(y, u, v), uYuvKg), 0.0, 1.0);
    float b = clamp(dot(vec3(y, u, v), uYuvKb), 0.0, 1.0);
    frag_col = vec4(r, g, b, 1.0);
}

#version 330 core
uniform sampler2D uYtex;
uniform sampler2D uUtex;
uniform sampler2D uVtex;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
uniform vec3 uYuvKr = vec3(1.0, 0.0, 1.402); // R = dot(vec3(Y,U,V), uYuvKr), BT.601 default
uniform vec3 uYuvKg = vec3(1.0, -0.344, -0.714); // coefficients injected per color matrix
uniform vec3 uYuvKb = vec3(1.0, 1.772, 0.0); // (see imagecolormatrix.h)
void main() {
    float y = (texture(uYtex, uv).r * 65535.0 - 64.0) / 876.0;
    float u = (texture(uUtex, uv).r * 65535.0 - 512.0) / 896.0;
    float v = (texture(uVtex, uv).r * 65535.0 - 512.0) / 896.0;
    float r = clamp(dot(vec3(y, u, v), uYuvKr), 0.0, 1.0);
    float g = clamp(dot(vec3(y, u, v), uYuvKg), 0.0, 1.0);
    float b = clamp(dot(vec3(y, u, v), uYuvKb), 0.0, 1.0);
    frag_col = vec4(r, g, b, 1.0);
}

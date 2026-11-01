#version 330 core
uniform sampler2D display;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
uniform vec3 uYuvKr = vec3(1.0, 0.0, 1.402); // R = dot(vec3(Y,U,V), uYuvKr), BT.601 default
uniform vec3 uYuvKg = vec3(1.0, -0.344, -0.714); // coefficients injected per color matrix
uniform vec3 uYuvKb = vec3(1.0, 1.772, 0.0); // (see imagecolormatrix.h)
void main() {
    vec4 texel = texture(display, uv);
    // AYUV memory order: A Y U V (GL_RGBA8: .r=A, .g=Y, .b=U, .a=V)
    float y = (texel.g * 255.0 - 16.0) / 219.0;
    float u = (texel.b * 255.0 - 128.0) / 224.0;
    float v = (texel.a * 255.0 - 128.0) / 224.0;
    float r = clamp(dot(vec3(y, u, v), uYuvKr), 0.0, 1.0);
    float g = clamp(dot(vec3(y, u, v), uYuvKg), 0.0, 1.0);
    float b = clamp(dot(vec3(y, u, v), uYuvKb), 0.0, 1.0);
    frag_col = vec4(r, g, b, texel.r);
}

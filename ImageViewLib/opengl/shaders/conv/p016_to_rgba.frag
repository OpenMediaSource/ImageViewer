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
    // P016: full 16-bit Y + interleaved UV (BT.601 limited range scaled 8->16).
    // Limited range black/white scaled by 256: Y_black=4096, Y_white=60160 -> range 56064.
    // UV centered at 32768, range 57344.
    float y = (texture(uYtex, uv).r * 65535.0 - 4096.0) / 56064.0;
    vec2 uv_ = texture(uUVtex, uv).rg;
    float u = (uv_.r * 65535.0 - 32768.0) / 57344.0;
    float v = (uv_.g * 65535.0 - 32768.0) / 57344.0;
    float r = clamp(dot(vec3(y, u, v), uYuvKr), 0.0, 1.0);
    float g = clamp(dot(vec3(y, u, v), uYuvKg), 0.0, 1.0);
    float b = clamp(dot(vec3(y, u, v), uYuvKb), 0.0, 1.0);
    frag_col = vec4(r, g, b, 1.0);
}

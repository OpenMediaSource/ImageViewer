#version 330 core
uniform sampler2D uRtex;
uniform sampler2D uGtex;
uniform sampler2D uBtex;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    float r = texture(uRtex, uv).r;
    float g = texture(uGtex, uv).r;
    float b = texture(uBtex, uv).r;
    frag_col = vec4(r, g, b, 1.0);
}

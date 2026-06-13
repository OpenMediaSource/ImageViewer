#version 330 core
uniform sampler2D display;
uniform vec2 res;
in vec2 uv;
out vec4 frag_col;
void main() {
    float luma = texture(display, uv).r;
    frag_col = vec4(luma, luma, luma, 1.0);
}

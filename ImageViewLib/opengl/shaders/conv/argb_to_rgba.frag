#version 330 core
uniform sampler2D display;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    frag_col = texture(display, uv).gbar;
}

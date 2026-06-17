#version 330 core
uniform sampler2D display;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // BGR24: memory order B,G,R. GL_RGB8 interprets as R=B,G=G,B=R.
    frag_col = vec4(texture(display, uv).bgr, 1.0);
}

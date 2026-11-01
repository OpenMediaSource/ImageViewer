#version 330 core
uniform sampler2D display;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // BT.601 limited-range luma.  The full-resolution pass writes Y into R.
    vec3 rgb = texture(display, uv).rgb;
    float y = 16.0 + 219.0 * (0.299 * rgb.r + 0.587 * rgb.g + 0.114 * rgb.b);
    frag_col = vec4(clamp(y, 0.0, 255.0) / 255.0, 0.0, 0.0, 1.0);
}

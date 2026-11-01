#version 330 core
uniform sampler2D display;
uniform vec3 uYuvYc = vec3(0.299, 0.587, 0.114); // luma weights, BT.601 default
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    // Limited-range luma (Y in [16,235]); luma weights are injected per
    // color matrix (see imagecolormatrix.h).  The full-resolution pass
    // writes Y into R.
    vec3 rgb = texture(display, uv).rgb;
    float y = 16.0 + 219.0 * dot(rgb, uYuvYc);
    frag_col = vec4(clamp(y, 0.0, 255.0) / 255.0, 0.0, 0.0, 1.0);
}

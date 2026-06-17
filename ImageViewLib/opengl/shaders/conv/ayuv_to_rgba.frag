#version 330 core
uniform sampler2D display;
uniform vec2 res;
in vec2 uv;
layout(location=0) out vec4 frag_col;
void main() {
    vec4 texel = texture(display, uv);
    // AYUV memory order: A Y U V (GL_RGBA8: .r=A, .g=Y, .b=U, .a=V)
    float y = (texel.g * 255.0 - 16.0) / 219.0;
    float u = (texel.b * 255.0 - 128.0) / 224.0;
    float v = (texel.a * 255.0 - 128.0) / 224.0;
    float r = clamp(y + 1.402 * v, 0.0, 1.0);
    float g = clamp(y - 0.344 * u - 0.714 * v, 0.0, 1.0);
    float b = clamp(y + 1.772 * u, 0.0, 1.0);
    frag_col = vec4(r, g, b, texel.r);
}

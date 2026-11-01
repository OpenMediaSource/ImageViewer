#version 330 core
uniform sampler2D display;
layout(location=0) out vec4 frag_col;
void main() {
    // YUY2 (YUYV) packs two pixels into Y0 U Y1 V.  One output texel covers
    // two source columns, so sample both pixels explicitly and average their
    // chroma while keeping each luma sample separate.
    ivec2 dst = ivec2(gl_FragCoord.xy);
    vec3 rgb0 = texelFetch(display, ivec2(dst.x * 2, dst.y), 0).rgb;
    vec3 rgb1 = texelFetch(display, ivec2(dst.x * 2 + 1, dst.y), 0).rgb;
    vec3 rgb = (rgb0 + rgb1) * 0.5;

    float y0 = 16.0 + 219.0 * (0.299 * rgb0.r + 0.587 * rgb0.g + 0.114 * rgb0.b);
    float y1 = 16.0 + 219.0 * (0.299 * rgb1.r + 0.587 * rgb1.g + 0.114 * rgb1.b);
    float u = 128.0 + 224.0 * (-0.168736 * rgb.r - 0.331264 * rgb.g + 0.5 * rgb.b);
    float v = 128.0 + 224.0 * (0.5 * rgb.r - 0.418688 * rgb.g - 0.081312 * rgb.b);

    frag_col = vec4(clamp(y0, 0.0, 255.0) / 255.0,
                    clamp(u, 0.0, 255.0) / 255.0,
                    clamp(y1, 0.0, 255.0) / 255.0,
                    clamp(v, 0.0, 255.0) / 255.0);
}

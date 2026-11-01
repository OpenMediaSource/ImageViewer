#version 330 core
uniform sampler2D display;
uniform vec3 uYuvYc = vec3(0.299, 0.587, 0.114); // luma weights, BT.601 default
uniform vec3 uYuvUc = vec3(-0.168736, -0.331264, 0.5); // Cb weights, injected per color matrix
uniform vec3 uYuvVc = vec3(0.5, -0.418688, -0.081312); // Cr weights (see imagecolormatrix.h)
layout(location=0) out vec4 frag_col;
void main() {
    // YUY2 (YUYV) packs two pixels into Y0 U Y1 V.  One output texel covers
    // two source columns, so sample both pixels explicitly and average their
    // chroma while keeping each luma sample separate.
    ivec2 dst = ivec2(gl_FragCoord.xy);
    vec3 rgb0 = texelFetch(display, ivec2(dst.x * 2, dst.y), 0).rgb;
    vec3 rgb1 = texelFetch(display, ivec2(dst.x * 2 + 1, dst.y), 0).rgb;
    vec3 rgb = (rgb0 + rgb1) * 0.5;

    float y0 = 16.0 + 219.0 * dot(rgb0, uYuvYc);
    float y1 = 16.0 + 219.0 * dot(rgb1, uYuvYc);
    float u = 128.0 + 224.0 * dot(rgb, uYuvUc);
    float v = 128.0 + 224.0 * dot(rgb, uYuvVc);

    frag_col = vec4(clamp(y0, 0.0, 255.0) / 255.0,
                    clamp(u, 0.0, 255.0) / 255.0,
                    clamp(y1, 0.0, 255.0) / 255.0,
                    clamp(v, 0.0, 255.0) / 255.0);
}

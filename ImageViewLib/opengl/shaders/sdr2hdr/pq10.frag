#version 330 core

uniform sampler2D display;
uniform float uSdrWhiteNits;
uniform float uDiffuseWhiteNits;
uniform float uPeakNits;
uniform float uKnee;
uniform float uGamma;

in vec2 uv;
layout(location = 0) out uvec4 frag_col;

const float kDither[64] = float[64](
     0.0, 32.0,  8.0, 40.0,  2.0, 34.0, 10.0, 42.0,
    48.0, 16.0, 56.0, 24.0, 50.0, 18.0, 58.0, 26.0,
    12.0, 44.0,  4.0, 36.0, 14.0, 46.0,  6.0, 38.0,
    60.0, 28.0, 52.0, 20.0, 62.0, 30.0, 54.0, 22.0,
     3.0, 35.0, 11.0, 43.0,  1.0, 33.0,  9.0, 41.0,
    51.0, 19.0, 59.0, 27.0, 49.0, 17.0, 57.0, 25.0,
    15.0, 47.0,  7.0, 39.0, 13.0, 45.0,  5.0, 37.0,
    63.0, 31.0, 55.0, 23.0, 61.0, 29.0, 53.0, 21.0
);

const mat3 k709To2020 = mat3(
    0.6274040, 0.0690970, 0.0163916,
    0.3292820, 0.9195400, 0.0880132,
    0.0433136, 0.0113612, 0.8955950
);

vec3 PqEncode(vec3 nits)
{
    const float m1 = 2610.0 / 16384.0;
    const float m2 = 2523.0 / 32.0;
    const float c1 = 3424.0 / 4096.0;
    const float c2 = 2413.0 / 128.0;
    const float c3 = 2392.0 / 128.0;

    vec3 y = pow(clamp(nits / 10000.0, 0.0, 1.0), vec3(m1));
    return pow((c1 + c2 * y) / (1.0 + c3 * y), vec3(m2));
}

void main()
{
    // The source texture uses an sRGB internal format, so texture() returns
    // linear-light BT.709 values.
    vec3 rgb709 = clamp(texture(display, uv).rgb, 0.0, 1.0);

    float y = dot(rgb709, vec3(0.2126, 0.7152, 0.0722));
    float lumaSdr = max(y * uSdrWhiteNits, 1.0e-6);
    float lumaHdr = y * uDiffuseWhiteNits;

    if (y > uKnee) {
        float t = clamp((y - uKnee) / max(1.0 - uKnee, 1.0e-6), 0.0, 1.0);
        lumaHdr += (uPeakNits - uDiffuseWhiteNits) * pow(t, uGamma);
    }

    vec3 nits709 = rgb709 * uSdrWhiteNits * (lumaHdr / lumaSdr);
    vec3 nits2020 = k709To2020 * nits709;
    vec3 pq = PqEncode(max(nits2020, vec3(0.0)));

    int bx = int(gl_FragCoord.x) & 7;
    int by = int(gl_FragCoord.y) & 7;
    float dither = (kDither[by * 8 + bx] + 0.5) / 64.0 - 0.5;

    uvec3 q = uvec3(clamp(floor(pq * 1023.0 + dither + 0.5),
                          0.0, 1023.0));
    frag_col = uvec4(q, 1023u);
}

#version 330 core

uniform sampler2D uSource;
uniform int uTransfer;      // 0 = PQ, 1 = HLG, 2 = linear Radiance
uniform float uSampleScale; // 65535 / maxSample for PQ/HLG, 1 for linear
uniform float uAlphaScale;  // same scaling for the alpha channel
uniform int uBt2020;        // 1 = BT.2020 primaries
uniform int uOperator;      // 0 = BT.2390, 1 = Reinhard, 2 = none
uniform float uTargetNits;
uniform float uPeakNits;
uniform float uExposureGain;
uniform float uHlgPeak;
uniform int uSrcChannels;

in vec2 uv;
layout(location = 0) out vec4 fragColor;

const float kPqM1 = 2610.0 / 16384.0;
const float kPqM2 = 2523.0 / 32.0;
const float kPqC1 = 3424.0 / 4096.0;
const float kPqC2 = 2413.0 / 128.0;
const float kPqC3 = 2392.0 / 128.0;

const float kHlgA = 0.17883277;
const float kHlgB = 0.28466892;
const float kHlgC = 0.55991073;
const float kHlgGamma = 1.2;

const float kBayer4x4[16] = float[16](
     0.0 / 16.0,  8.0 / 16.0,  2.0 / 16.0, 10.0 / 16.0,
    12.0 / 16.0,  4.0 / 16.0, 14.0 / 16.0,  6.0 / 16.0,
     3.0 / 16.0, 11.0 / 16.0,  1.0 / 16.0,  9.0 / 16.0,
    15.0 / 16.0,  7.0 / 16.0, 13.0 / 16.0,  5.0 / 16.0
);

float PqToNits(float pq)
{
    float n = clamp(pq, 0.0, 1.0);
    if (n <= 0.0)
        return 0.0;

    float powered = pow(n, 1.0 / kPqM2);
    float numerator = max(powered - kPqC1, 0.0);
    float denominator = kPqC2 - kPqC3 * powered;
    if (denominator <= 0.0)
        return 10000.0;

    return 10000.0 * pow(numerator / denominator, 1.0 / kPqM1);
}

float NitsToPq(float nits)
{
    float x = clamp(nits / 10000.0, 0.0, 1.0);
    if (x <= 0.0)
        return 0.0;

    float powered = pow(x, kPqM1);
    return pow((kPqC1 + kPqC2 * powered) / (1.0 + kPqC3 * powered), kPqM2);
}

float HlgInverseOetf(float signal)
{
    float e = clamp(signal, 0.0, 1.0);
    if (e <= 0.0)
        return 0.0;
    if (e <= 0.5)
        return (e * e) / 3.0;
    return (exp((e - kHlgC) / kHlgA) + kHlgB) / 12.0;
}

vec3 SourceNits(vec3 c)
{
    if (uTransfer == 0) {
        return vec3(PqToNits(c.r), PqToNits(c.g), PqToNits(c.b));
    }
    if (uTransfer == 1) {
        vec3 scene = vec3(HlgInverseOetf(c.r),
                          HlgInverseOetf(c.g),
                          HlgInverseOetf(c.b));
        float luma = dot(scene, vec3(0.2627, 0.6780, 0.0593));
        if (luma <= 0.0)
            return vec3(0.0);
        float gain = uHlgPeak * pow(luma, kHlgGamma - 1.0);
        return scene * gain;
    }
    return max(c, vec3(0.0)) * 100.0;
}

float Luma(vec3 c)
{
    if (uBt2020 != 0)
        return dot(c, vec3(0.2627, 0.6780, 0.0593));
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

float Reinhard(float nits)
{
    float x = clamp(nits / uPeakNits, 0.0, 1.0);
    return uTargetNits * (2.0 * x) / (1.0 + x);
}

float Bt2390(float nits)
{
    if (nits <= 0.0)
        return 0.0;

    float pqPeak = NitsToPq(uPeakNits);
    if (pqPeak <= 0.0)
        return nits;

    float maxLum = clamp(NitsToPq(uTargetNits) / pqPeak, 0.0, 1.0);
    if (maxLum >= 1.0)
        return min(nits, uTargetNits);

    float ks = 1.5 * maxLum - 0.5;
    if (ks <= 0.0)
        return Reinhard(nits);

    float e1 = clamp(NitsToPq(nits) / pqPeak, 0.0, 1.0);
    float e2 = e1;
    if (e1 >= ks) {
        float span = 1.0 - ks;
        float t = (e1 - ks) / span;
        float t2 = t * t;
        float t3 = t2 * t;
        e2 = (2.0 * t3 - 3.0 * t2 + 1.0) * ks
           + (t3 - 2.0 * t2 + t) * span
           + (-2.0 * t3 + 3.0 * t2) * maxLum;
        e2 = clamp(e2, 0.0, maxLum);
    }
    return PqToNits(e2 * pqPeak);
}

float ApplyOperator(float nits)
{
    if (uOperator == 2)
        return nits;
    if (uPeakNits <= uTargetNits)
        return min(nits, uTargetNits);
    if (uOperator == 1)
        return Reinhard(nits);
    return Bt2390(nits);
}

vec3 Bt2020ToBt709(vec3 c)
{
    return vec3(
         1.6605 * c.r - 0.5876 * c.g - 0.0728 * c.b,
        -0.1246 * c.r + 1.1329 * c.g - 0.0083 * c.b,
        -0.0182 * c.r - 0.1006 * c.g + 1.1187 * c.b);
}

float EncodeSrgb(float linear, float dither)
{
    float c = clamp(linear, 0.0, 1.0);
    float s;
    if (c <= 0.0031308)
        s = 12.92 * c;
    else
        s = 1.055 * pow(c, 1.0 / 2.4) - 0.055;
    s = clamp(s + dither, 0.0, 1.0);
    return floor(s * 255.0 + 0.5) / 255.0;
}

void main()
{
    vec4 raw = texture(uSource, uv);
    vec3 nits = SourceNits(raw.rgb * uSampleScale) * uExposureGain;

    float luma = Luma(nits);
    if (luma > 0.0) {
        float mapped = ApplyOperator(luma);
        nits *= mapped / luma;
    }

    if (uBt2020 != 0)
        nits = Bt2020ToBt709(nits);

    vec3 linear = nits / uTargetNits;

    int bx = int(gl_FragCoord.x) & 3;
    int by = int(gl_FragCoord.y) & 3;
    float dither = (kBayer4x4[by * 4 + bx] - 0.5) / 255.0;

    vec3 srgb = vec3(EncodeSrgb(linear.r, dither),
                     EncodeSrgb(linear.g, dither),
                     EncodeSrgb(linear.b, dither));

    float alpha = 1.0;
    if (uSrcChannels == 4) {
        if (uTransfer == 2)
            alpha = EncodeSrgb(raw.a, 0.0);
        else
            alpha = raw.a * uAlphaScale;
    }

    fragColor = vec4(srgb, alpha);
}

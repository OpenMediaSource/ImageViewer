#version 330 core

uniform sampler2D display;
uniform sampler2D watermark;
uniform vec2 res;

uniform int watermarkEnabled = 0;
uniform vec3 watermarkColor = vec3(1.0);
uniform float watermarkOpacity = 0.35;
uniform vec2 watermarkCenter = vec2(0.5);
uniform float watermarkHeight = 0.15;
uniform float watermarkAngle = -30.0;
uniform int watermarkTile = 0;
uniform float watermarkSpacing = 0.25;

in vec2 uv;
layout(location=0) out vec4 frag_col;

void main()
{
    vec4 base = texture(display, uv);
    if (watermarkEnabled == 0)
    {
        frag_col = base;
        return;
    }

    vec2 fc = uv * res;
    vec2 center = watermarkCenter * res;
    vec2 p = fc - center;

    float angle = radians(watermarkAngle);
    float ca = cos(angle);
    float sa = sin(angle);
    p = mat2(ca, -sa, sa, ca) * p;

    vec2 wmSize = vec2(textureSize(watermark, 0));
    float h = max(watermarkHeight * res.y, 1.0);
    float w = h * wmSize.x / max(wmSize.y, 1.0);

    vec2 local;
    if (watermarkTile != 0)
    {
        vec2 cell = vec2(w, h) * (1.0 + max(watermarkSpacing, 0.0));
        local = fract((p + cell * 0.5) / cell);
    }
    else
    {
        local = p / vec2(w, h) + 0.5;
        if (local.x < 0.0 || local.x > 1.0 ||
            local.y < 0.0 || local.y > 1.0)
        {
            frag_col = base;
            return;
        }
    }

    local.y = 1.0 - local.y;
    float mask = texture(watermark, local).a;
    float alpha = clamp(mask * watermarkOpacity, 0.0, 1.0);
    frag_col = vec4(mix(base.rgb, watermarkColor, alpha), base.a);
}

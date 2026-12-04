#version 440
// From kde_simplegrid (simplegrid/contents/ui/gloss.frag), unchanged.
// glossy highlight on a tilted tile, drawn like an old game: a soft white falloff around the pointer,
// snapped to a few flat levels with a 4x4 ordered (Bayer) dither in chunky pixels, so the light fades
// out as thinning dots instead of a visible edge. Cut to the tile's rounded shape.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;      // item size, px
    vec2 center;    // pointer, px
    float reach;    // falloff radius, px
    float corner;   // tile corner radius, px
    float strength; // alpha at the center
    float levels;   // flat brightness levels above zero
    float pixel;    // dither dot size, px
};

float roundedBox(vec2 p, vec2 halfSize, float r)
{
    vec2 q = abs(p) - halfSize + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

// Bayer thresholds built arithmetically (the GLSL ES / 1.20 targets reject constant arrays)
float bayer2(vec2 a)
{
    a = floor(a);
    return fract(a.x / 2.0 + a.y * a.y * 0.75);
}

// 4x4 Bayer threshold in [0, 1)
float bayer4(vec2 cell)
{
    return bayer2(0.5 * cell) * 0.25 + bayer2(cell) + 1.0 / 32.0;
}

void main()
{
    vec2 p = qt_TexCoord0 * size;
    float mask = clamp(0.5 - roundedBox(p - size * 0.5, size * 0.5, corner), 0.0, 1.0);

    // sample the light at the dot's centre so each dot is one flat colour
    vec2 cell = floor(p / pixel);
    vec2 dotCenter = (cell + 0.5) * pixel;
    float t = clamp(1.0 - distance(dotCenter, center) / reach, 0.0, 1.0);
    float light = t * t;

    float q = floor(light * levels + bayer4(cell)) / levels;

    fragColor = vec4(strength * q) * mask * qt_Opacity; // premultiplied white
}

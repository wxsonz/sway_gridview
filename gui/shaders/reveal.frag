#version 440
// gui/shaders/reveal.frag: a window's first frame fading in, drawn like an
// old game: overexposed at first and settling to its own brightness, while
// its dots come in through a 4x4 ordered (Bayer) dither in chunky pixels,
// so it fills in instead of turning see-through. One texture read a pixel.
// The Bayer helpers are gloss.frag's. gui/qml/CONTRACT.md B1

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;      // item size, px
    float reveal;   // 0 nothing .. 1 all of it, at its own exposure
    float pixel;    // dither dot size, px
    float hasFrame; // 1: the source; 0: a plain card of colour card
    vec4 card;
    float windowOpacity; // how opaque the app draws itself (seethrough.frag)
};

layout(binding = 1) uniform sampler2D source;

// how far over its exposure it starts, in stops
const float STOPS = 2.0;
// and how much it starts washed toward white, so dark windows show it too
const float WASH = 0.35;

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
    // 1. dithered in: a dot shows once reveal passes its threshold
    vec2 cell = floor(qt_TexCoord0 * size / pixel);
    if (reveal <= bayer4(cell)) {
        fragColor = vec4(0.0);
        return;
    }

    // 2. the exposure: brighter and washed out early, its own at the end
    // (premultiplied, so colour stays under alpha)
    vec4 c = hasFrame > 0.5 ? texture(source, qt_TexCoord0) : card;
    float over = 1.0 - reveal;
    c.rgb = min(c.rgb * exp2(STOPS * over), vec3(c.a));
    c.rgb = c.rgb + (vec3(c.a) - c.rgb) * WASH * over * over;

    fragColor = vec4(c.rgb, c.a * windowOpacity) * qt_Opacity;
}

#version 440
// a soft shadow under a rounded box, worked out per pixel from the box's
// signed distance: no blur pass, so one per window stays cheap. The box
// sits inside the item, which reaches `blur` past it on every side.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;      // item size, px
    vec4 shape;     // the box in the item: x, y, w, h, px
    float corner;   // its corner radius, px
    float blur;     // how far the shadow fades out, px
    float strength; // alpha under the box
    vec4 hole;      // none here (x, y, w, h, px): a see-through window
};

float roundedBox(vec2 p, vec2 halfSize, float r)
{
    vec2 q = abs(p) - halfSize + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

void main()
{
    vec2 p = qt_TexCoord0 * size;
    vec2 halfSize = shape.zw * 0.5;
    float d = roundedBox(p - shape.xy - halfSize, halfSize, min(corner, min(halfSize.x, halfSize.y)));
    // 1 inside, easing to 0 over `blur` outside: smoothstep reads like a
    // gaussian's tail at this size
    float a = 1.0 - smoothstep(-0.5 * blur, blur, d);
    if (p.x >= hole.x && p.x < hole.x + hole.z && p.y >= hole.y
        && p.y < hole.y + hole.w) {
        a = 0.0;
    }
    fragColor = vec4(0.0, 0.0, 0.0, strength * a * a) * qt_Opacity;
}

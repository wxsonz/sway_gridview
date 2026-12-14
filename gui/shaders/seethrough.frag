#version 440
// gui/shaders/seethrough.frag: a window whose app draws itself see-through
// (core/settings' --window-opacity). sway copied it onto black, so the
// copy is already its colour times its alpha (premultiplied): it goes in
// as it is, with that alpha, and whatever is under shows through as it
// does on the desktop. gui/qml/CONTRACT.md B11

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float windowOpacity; // how opaque the app draws itself, 0..1
};

layout(binding = 1) uniform sampler2D source;

void main()
{
    vec4 c = texture(source, qt_TexCoord0);
    fragColor = vec4(c.rgb, c.a * windowOpacity) * qt_Opacity;
}

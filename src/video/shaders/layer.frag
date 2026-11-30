#version 450
layout(set = 0, binding = 1) uniform sampler2D layers[2];
layout(push_constant) uniform PC { vec4 rect; vec4 uvrect; uint index; } pc;
layout(location = 0) in vec2 i_uv;
layout(location = 0) out vec4 o;
void main() {
    o = texture(layers[pc.index], i_uv);
    if (o.a <= 0.0) discard;
}

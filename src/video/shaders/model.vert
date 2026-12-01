#version 450
// Real3D polygons: view-space positions projected like the Real3D (MAME's
// construction): x and y scaled by the viewport's frustum, w = -z.
// Reversed depth (near plane at 1.0, depth = near / w).
layout(location = 0) in vec3 pos;
layout(location = 1) in vec2 uv;
layout(location = 2) in float shade;
layout(location = 3) in uint color;
layout(location = 4) in uint tex0;
layout(location = 5) in uint flags;
layout(push_constant) uniform PC { vec4 proj; vec4 fog; vec4 fogp; } pc; // proj: sx, sy, near; fog: rgb, ambient; fogp: density, start
layout(location = 0) out vec2 o_uv;
layout(location = 1) out float o_shade;
layout(location = 2) flat out vec4 o_color;
layout(location = 3) flat out uint o_tex0;
layout(location = 4) flat out uint o_flags;
layout(location = 5) out float o_depth;   // distance along the view axis (fog)
void main() {
    float w = -pos.z;
    gl_Position = vec4(pos.x * pc.proj.x * 0.5, pos.y * pc.proj.y * 0.5, pc.proj.z, w);
    o_uv = uv;
    o_shade = shade;
    o_color = unpackUnorm4x8(color);
    o_tex0 = tex0;
    o_flags = flags;
    o_depth = -pos.z;
}

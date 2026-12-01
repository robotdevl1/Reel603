#version 450
// Real3D texturing and shading. The texture sheets hold the raw 16-bit
// texels; the format is decoded here (formats as MAME 0.289 decodes them).
layout(set = 0, binding = 0) uniform usampler2DArray sheets;
layout(location = 0) in vec2 i_uv;
layout(location = 1) in float i_shade;
layout(location = 2) flat in vec4 i_color;
layout(location = 3) flat in uint i_tex0;
layout(location = 4) flat in uint i_flags;
layout(location = 5) in float i_depth;
layout(push_constant) uniform PC { vec4 proj; vec4 fog; vec4 fogp; } pc;
layout(location = 0) out vec4 o;

vec4 decode(uint t, uint fmt) {
    switch (fmt) {
    case 0u: return vec4(float((t >> 10) & 31u), float((t >> 5) & 31u), float(t & 31u), 31.0 * float(1u - ((t >> 15) & 1u))) / 31.0;
    case 1u: case 2u: { float l = float(t & 15u) / 15.0; return vec4(l, l, l, float((t >> 4) & 15u) / 15.0); }
    case 3u: { float l = float((t >> 8) & 15u) / 15.0; return vec4(l, l, l, float((t >> 12) & 15u) / 15.0); }
    case 4u: { uint p = t >> 8; float l = float((p >> 4) & 15u) / 15.0; return vec4(l, l, l, float(p & 15u) / 15.0); }
    case 5u: { float l = float(t & 255u) / 255.0; return vec4(l, l, l, 1.0); }
    case 6u: { float l = float((t >> 8) & 255u) / 255.0; return vec4(l, l, l, 1.0); }
    default: return vec4(float((t >> 12) & 15u), float((t >> 8) & 15u), float((t >> 4) & 15u), float(t & 15u)) / 15.0;
    }
}

int wrap(int i, int size, bool mirror) {
    if (mirror) {
        int m = i & (2 * size - 1);
        return m < size ? m : 2 * size - 1 - m;
    }
    return i & (size - 1);
}

vec4 fetch(ivec2 base, ivec2 size, ivec2 p, uint page, uint fmt) {
    bool mu = (i_flags & 2u) != 0u, mv = (i_flags & 4u) != 0u;
    ivec2 q = ivec2(wrap(p.x, size.x, mu), wrap(p.y, size.y, mv));
    return decode(texelFetch(sheets, ivec3(base + q, int(page)), 0).r, fmt);
}

void main() {
    vec4 c;
    bool translucent = (i_flags & 32u) != 0u;
    if ((i_flags & 1u) != 0u) {
        ivec2 base = ivec2(int(i_tex0 & 63u) * 32, int((i_tex0 >> 6) & 31u) * 32);
        ivec2 size = ivec2(32 << int((i_tex0 >> 11) & 7u), 32 << int((i_tex0 >> 14) & 7u));
        uint fmt = (i_tex0 >> 17) & 7u, page = (i_tex0 >> 20) & 1u;
        vec2 st = i_uv;
        ivec2 i0 = ivec2(floor(st));
        vec2 f = st - floor(st);
        vec4 t00 = fetch(base, size, i0, page, fmt);
        vec4 t10 = fetch(base, size, i0 + ivec2(1, 0), page, fmt);
        vec4 t01 = fetch(base, size, i0 + ivec2(0, 1), page, fmt);
        vec4 t11 = fetch(base, size, i0 + ivec2(1, 1), page, fmt);
        vec4 t = mix(mix(t00, t10, f.x), mix(t01, t11, f.x), f.y);
        vec3 rgb = t.rgb;
        if ((i_flags & 16u) != 0u) rgb *= i_color.rgb;
        rgb *= i_shade;
        if ((i_flags & 8u) != 0u && t.a < 0.97) discard;   // contour (alpha test)
        // the texture's alpha counts only when the polygon's translucency mode asks for it
        float ta = ((i_flags & 64u) != 0u) ? t.a : 1.0;
        c = vec4(rgb, translucent ? ta * i_color.a : 1.0);
    } else {
        c = vec4(i_color.rgb * i_shade, translucent ? i_color.a : 1.0);
    }
    if (translucent && c.a < 1.0 / 32.0) discard;
    // fog: by the distance along the view axis, scaled by the polygon's light modifier
    float lm = float((i_flags >> 8) & 31u) / 16.0;
    float f = lm * clamp(pc.fogp.y + i_depth * pc.fogp.x, 0.0, 1.0);
    c.rgb = mix(c.rgb, pc.fog.rgb * pc.fog.a, f);
    o = c;
}

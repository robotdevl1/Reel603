#version 450
// The front end's 2D: textured quads (text, the logo), rounded rectangles
// with soft edges (panels, shadows, outlines) and the animated background:
// a lake at sunrise drawn from noise. Placeholder art: our own, made here.
layout(push_constant) uniform PC { vec2 screen; float time; float pad; } pc;
layout(set = 0, binding = 0) uniform sampler2D atlas;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;
layout(location = 2) flat in vec4 shape;
layout(location = 3) flat in float border;
layout(location = 4) flat in uint mode;
layout(location = 0) out vec4 out_color;

// ---- noise
float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x),
               mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p, int oct) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < oct; i++) { v += a * noise(p); p = p * 2.03 + vec2(17.1, 9.2); a *= 0.5; }
    return v;
}
float fbm1(float x) { return fbm(vec2(x, 0.37), 5); }

// ---- the scene (y up, 0 at the bottom; x in screen heights)
const float HORIZON = 0.40;

vec3 sky_colour(vec2 p, vec2 sun, bool clouds) {
    float t = clamp((p.y - HORIZON) / (1.0 - HORIZON), 0.0, 1.0);
    vec3 top = vec3(0.10, 0.15, 0.30);
    vec3 mid = vec3(0.38, 0.38, 0.58);
    vec3 low = vec3(0.93, 0.60, 0.45);
    vec3 hor = vec3(1.00, 0.84, 0.62);
    vec3 c = mix(hor, low, smoothstep(0.0, 0.12, t));
    c = mix(c, mid, smoothstep(0.10, 0.45, t));
    c = mix(c, top, smoothstep(0.40, 1.0, t));
    float d = length((p - sun) * vec2(1.0, 1.4));
    c += vec3(1.0, 0.72, 0.45) * (exp(-d * 5.0) * 0.45 + exp(-d * 22.0) * 0.5);
    c = mix(c, vec3(1.0, 0.97, 0.88), smoothstep(0.036, 0.030, length(p - sun)));
    if (clouds) {
        float band = smoothstep(0.15, 0.35, t) * (1.0 - smoothstep(0.75, 1.0, t));
        vec2 q = vec2(p.x * 1.6 + pc.time * 0.006, p.y * 6.0);
        float n = fbm(q + vec2(fbm(q * 0.7, 3) * 1.2, 0.0), 5);
        float m = smoothstep(0.50, 0.88, n) * band * 0.75;
        float lit = exp(-length(p - sun) * 1.6);
        vec3 cc = mix(vec3(0.34, 0.30, 0.48), vec3(1.0, 0.70, 0.58), clamp(lit * 1.4 + (1.0 - t) * 0.5, 0.0, 1.0));
        c = mix(c, cc, m * 0.85);
    }
    return c;
}

// the far shore: three ranges of hills, the nearest with pines; returns
// the colour and how much of the pixel is land
vec4 shore(vec2 p, vec3 haze) {
    if (p.y > HORIZON + 0.13 || p.x > 1.8) return vec4(0.0); // no hill reaches here
    float x = p.x;
    // hills on the left, open water towards the sun on the right
    float mf = smoothstep(1.75, 0.35, x), mm = smoothstep(1.25, 0.10, x), mn = smoothstep(0.85, 0.02, x);
    float far = HORIZON + (0.030 + 0.075 * fbm1(x * 1.3 + 11.0)) * mf;
    float mid = HORIZON + (0.012 + 0.060 * fbm1(x * 2.1 + 3.0)) * mm;
    float cell = x * 70.0;
    float tree = (1.0 - abs(fract(cell) - 0.5) * 2.0) * (0.25 + 0.75 * hash12(vec2(floor(cell), 3.0)));
    float near = HORIZON + (0.004 + 0.028 * fbm1(x * 3.3 + 7.0) + 0.022 * tree) * mn;
    float aa = 1.5 / pc.screen.y;
    vec4 r = vec4(0.0);
    float a = smoothstep(far + aa, far - aa, p.y);
    r = mix(r, vec4(mix(vec3(0.52, 0.47, 0.62), haze, 0.35), 1.0), a);
    a = smoothstep(mid + aa, mid - aa, p.y);
    r = mix(r, vec4(mix(vec3(0.28, 0.27, 0.42), haze, 0.18), 1.0), a);
    a = smoothstep(near + aa, near - aa, p.y);
    r = mix(r, vec4(0.10, 0.11, 0.19, 1.0), a);
    // mist on the water line
    float mist = exp(-max(p.y - HORIZON, 0.0) * 45.0) * r.a;
    r.rgb = mix(r.rgb, haze, mist * 0.55);
    return r;
}

vec3 above_water(vec2 p, vec2 sun, bool clouds) {
    vec3 haze = vec3(0.98, 0.78, 0.62);
    vec3 c = sky_colour(p, sun, clouds);
    vec4 s = shore(p, haze);
    return mix(c, s.rgb, s.a);
}

vec3 background(vec2 suv) {
    float aspect = pc.screen.x / pc.screen.y;
    vec2 p = vec2(suv.x * aspect, 1.0 - suv.y);
    vec2 sun = vec2(aspect * 0.70, HORIZON + 0.085);
    vec3 c;
    if (p.y >= HORIZON) {
        c = above_water(p, sun, true);
    } else {
        float below = HORIZON - p.y;                 // 0 at the horizon
        float z = 0.05 / max(below, 1e-4);           // distance
        vec2 w = vec2((p.x - aspect * 0.5) * z, z);  // the water's plane
        float t = pc.time;
        vec2 q1 = w * vec2(9.0, 26.0) + vec2(t * 0.05, t * 0.16);
        vec2 q2 = w * vec2(23.0, 61.0) - vec2(t * 0.09, -t * 0.07);
        float e = 0.05;
        float h0 = fbm(q1, 4) + 0.4 * fbm(q2, 2);
        float hx = fbm(q1 + vec2(e, 0), 4) + 0.4 * fbm(q2 + vec2(e, 0), 2);
        float hy = fbm(q1 + vec2(0, e), 4) + 0.4 * fbm(q2 + vec2(0, e), 2);
        vec2 nrm = vec2(hx - h0, hy - h0) / e;
        // ripples grow towards the viewer but stay small on screen
        float amp = 0.0012 + below * 0.010;
        vec2 rp = vec2(p.x + nrm.x * amp, HORIZON + below * 0.92 + nrm.y * amp * 1.4);
        vec3 refl = above_water(rp, sun, true);
        float fres = mix(0.95, 0.35, smoothstep(0.0, 0.35, below));
        vec3 deep = mix(vec3(0.10, 0.22, 0.30), vec3(0.03, 0.09, 0.13), smoothstep(0.0, 0.4, below));
        c = mix(deep, refl, fres);
        // the sun's path on the water: a column of glints
        float width = 0.02 + below * 0.55;
        float col = exp(-pow((p.x - sun.x) / width, 2.0));
        float glint = pow(clamp(noise(w * vec2(40.0, 80.0) + vec2(t * 0.6, t * 1.3)) * 1.15 - 0.15, 0.0, 1.0), 10.0);
        c += vec3(1.0, 0.82, 0.55) * col * (0.20 + glint * 2.4) * (1.0 - smoothstep(0.0, 0.4, below) * 0.6);
        // a ring now and then, where a fish rose
        float cyc = 9.0;
        float age = mod(t, cyc);
        float k = floor(t / cyc);
        vec2 rc = vec2((hash12(vec2(k, 1.0)) - 0.5) * 1.2, 1.4 + hash12(vec2(k, 2.0)) * 1.6);
        float rd = length((w - rc) * vec2(1.0, 0.55));
        float ring = smoothstep(0.012, 0.0, abs(rd - age * 0.035)) * exp(-age * 0.45) * smoothstep(0.0, 0.3, age);
        c += vec3(1.0, 0.88, 0.72) * ring * 0.35;
        // soft line where water meets the shore
        c = mix(c, vec3(1.0, 0.84, 0.66), exp(-below * 160.0) * 0.35);
    }
    // drifting motes of light
    vec2 g = vec2(p.x * 9.0, p.y * 9.0 - pc.time * 0.035);
    vec2 id = floor(g);
    float rnd = hash12(id);
    if (rnd > 0.72) {
        vec2 off = vec2(hash12(id + 7.0), hash12(id + 13.0)) * 0.6 + 0.2;
        off.x += sin(pc.time * 0.3 + rnd * 40.0) * 0.12;
        float d = length(fract(g) - off);
        float tw = 0.5 + 0.5 * sin(pc.time * (0.8 + rnd) + rnd * 60.0);
        c += vec3(1.0, 0.85, 0.6) * smoothstep(0.05, 0.0, d) * tw * 0.35;
    }
    // vignette and a touch of grain (no banding in the gradients)
    float v = length(suv - 0.5);
    c *= 1.0 - 0.45 * pow(v * 1.25, 2.4);
    c += (hash12(gl_FragCoord.xy + fract(pc.time) * 113.0) - 0.5) / 160.0;
    return c;
}

float round_box(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

void main() {
    if (mode == 0u) {
        out_color = color * texture(atlas, uv);
    } else if (mode == 1u) {
        float d = round_box(uv, shape.xy, shape.z);
        if (border > 0.0) d = abs(d + border * 0.5) - border * 0.5;
        float f = max(shape.w, 0.6);
        float a = 1.0 - smoothstep(-f, f, d);
        out_color = vec4(color.rgb, color.a * a);
    } else {
        out_color = vec4(background(uv), 1.0) * color;
    }
}

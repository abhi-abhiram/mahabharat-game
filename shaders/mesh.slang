#include "common.slang"

struct VsData {
    float4x4 view_proj;
    float4x4 model;
    float4x4 normal;
    float4 carve;  // x: depth of the carving
};

// Per frame. Must match Light in src/renderer.cpp.
struct Light {
    float4x4 cascades[3];
    float4 splits;     // xyz: view depth where each cascade ends, w: 1 / shadow map size
    float4 texel;      // xyz: world size of a shadow texel per cascade
    float4 sun;        // xyz: direction towards the sun, w: how hard the painted bands are
    float4 sun_color;  // w: strength of the painted light
    float4 rim;        // xyz: direction towards the edge light
    float4 rim_color;
    float4 sky;        // rgb: fill from above, w: how much of the fill reaches the shaded side
    float4 ground;     // rgb: fill from below
    float4 eye;        // xyz: camera position, w: show cascades
    float4 forward;    // xyz: camera forward
};

struct MaterialData {
    float4 color;
    float4 pbr;  // x: metal, y: rough, z: uv tile, w: surface
};

// The tuning panel. Must match KnobsFs in src/renderer.cpp, and Surface in src/state.h.
struct Knobs {
    float4 steps;      // x: number of tones, y: how ragged their borders are, z: plain clay, w: clean paint over old
    float4 glints;     // x: glint strength, y: glint size, zw: where the edge light starts and is full
    float4 relief;     // x: dark creases, y: bright ridges, z: shade in corners, w: edge light strength
    float4 tints[7];   // rgb: tint, w: richness
    float4 shines[7];  // x: shine
};
static const int GOLD = 1, CLOTH = 2, GREEN = 3;

[[vk::binding(0, 1)]] ConstantBuffer<VsData> vsd;
[[vk::binding(0, 3)]] ConstantBuffer<Light> light;
[[vk::binding(1, 3)]] ConstantBuffer<MaterialData> mat;
[[vk::binding(2, 3)]] ConstantBuffer<Knobs> knobs;

[[vk::binding(0, 2)]] Sampler2D base_map;
[[vk::binding(1, 2)]] Sampler2D normal_map;
[[vk::binding(2, 2)]] Sampler2D mr_map;
[[vk::binding(3, 2)]] Sampler2D ao_map;
[[vk::binding(4, 2)]] Sampler2DArrayShadow shadow_map;

struct VIn {
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
    float3 tint : COLOR;
    float3 old : OLD;
    float4 soft : SOFT;
    float4 form : FORM;
};

struct VOut {
    float4 pos : SV_Position;
    float3 world : WORLD;
    centroid float3 normal : NORMAL;
    float2 uv : TEXCOORD;
    float3 tint : COLOR;
    float3 old : OLD;
    float4 form : FORM;
    float3 local : LOCAL;
};

[shader("vertex")]
VOut vs(VIn v) {
    float4 world = mul(vsd.model, float4(carved(v.pos, v.soft, vsd.carve.x), 1));
    VOut o;
    o.pos = mul(vsd.view_proj, world);
    o.world = world.xyz;
    o.normal = mul(vsd.normal, float4(lerp(v.soft.xyz, v.normal, vsd.carve.x), 0)).xyz;
    o.uv = v.uv;
    o.tint = v.tint;
    o.old = v.old;
    o.form = v.form;
    // Model space in meters, so brush strokes stick to models that move.
    o.local = v.pos * length(float3(vsd.model[0][0], vsd.model[1][0], vsd.model[2][0]));
    return o;
}

// Tangent frame from screen-space derivatives, so meshes don't need stored tangents.
// `width` is the size of a pixel in meters. Taken here because Slang emits SPIR-V 1.4, which SDL's
// Vulkan 1.0 device rejects, for ddx() in most other places.
float3 perturb(float3 n, float3 p, float2 uv, float3 tn, out float width) {
    float3 dp1 = ddx(p), dp2 = ddy(p);
    width = length(dp1);
    float2 duv1 = ddx(uv), duv2 = ddy(uv);
    float3 dp2perp = cross(dp2, n);
    float3 dp1perp = cross(n, dp1);
    float3 t = dp2perp * duv1.x + dp1perp * duv2.x;
    float3 b = dp2perp * duv1.y + dp1perp * duv2.y;
    float scale = rsqrt(max(max(dot(t, t), dot(b, b)), 1e-12));
    // glTF uv has v pointing down, so the bitangent flips.
    return normalize(t * scale * tn.x - b * scale * tn.y + n * tn.z);
}

// Karis' analytic fit of the split-sum BRDF lookup table.
float2 env_brdf(float nov, float rough) {
    const float4 c0 = float4(-1, -0.0275, -0.572, 0.022);
    const float4 c1 = float4(1, 0.0425, 1.04, -0.04);
    float4 r = rough * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * nov)) * r.x + r.y;
    return float2(-1.04, 1.04) * a004 + r.zw;
}

float d_ggx(float noh, float a) {
    float a2 = a * a;
    float f = noh * noh * (a2 - 1) + 1;
    return a2 / (PI * f * f);
}

float v_smith(float nov, float nol, float a) {
    float a2 = a * a;
    float gv = nol * sqrt(nov * nov * (1 - a2) + a2);
    float gl = nov * sqrt(nol * nol * (1 - a2) + a2);
    return 0.5 / max(gv + gl, 1e-5);
}

float3 f_schlick(float voh, float3 f0) {
    return f0 + (1 - f0) * pow(1 - voh, 5);
}

int cascade(float depth) {
    return depth < light.splits.x ? 0 : depth < light.splits.y ? 1 : 2;
}

float shadow(float3 world, float3 n, float depth) {
    if (depth > light.splits.z)
        return 1;
    int c = cascade(depth);
    float3 p = world + n * light.texel[c] * 1.5;
    float4 s = mul(light.cascades[c], float4(p, 1));
    float2 uv = s.xy * float2(0.5, -0.5) + 0.5;
    float sum = 0;
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            sum += shadow_map.SampleCmpLevelZero(float3(uv + float2(x, y) * light.splits.w, c), s.z);
    return sum / 9;
}

// Light in a few flat steps with rough edges, as if laid down with a brush.
float paint(float x, float stroke, float width) {
    float tones = knobs.steps.x;
    float s = saturate(x) * tones + stroke * smoothstep(-.1, .1, x);
    float edge = max(lerp(.05, .07, knobs.steps.y), width * 3);
    float t = saturate((floor(s) + smoothstep(.5 - edge, .5 + edge, frac(s))) / tones);
    return lerp(saturate(x), t, light.sun.w);
}

// What polished metal sees: sky over ground, with the two lights as soft glowing panels.
float3 studio(float3 d, float rough) {
    float blur = .12 + rough;
    float3 c = lerp(light.ground.rgb, light.sky.rgb, smoothstep(-blur, blur, d.y));
    float tight = lerp(24, 3, sqrt(rough));
    c += light.sun_color.rgb * .22 * pow(saturate(dot(d, light.sun.xyz)), tight);
    c += light.rim_color.rgb * .16 * pow(saturate(dot(d, light.rim.xyz)), tight);
    return c;
}

float3 grade(float3 c, int surface) {
    float4 tint = knobs.tints[surface];
    return max(lerp(dot(c, float3(.2126, .7152, .0722)), c, tint.w), 0) * tint.rgb;
}

[shader("fragment")]
float4 fs(VOut i) : SV_Target {
    float2 uv = i.uv * mat.pbr.z;
    float3 geo = normalize(i.normal);
    float width;
    float3 n = perturb(geo, i.world, uv, normal_map.Sample(uv).xyz * 2 - 1, width);

    int surface = int(mat.pbr.w + .5);
    if (surface == CLOTH && i.form.w > .5)
        surface = GREEN;
    float3 base = lerp(i.old, i.tint, knobs.steps.w);
    base = lerp(grade(base, surface), grade(base, GOLD), i.form.z);
    base *= exp(1.2 * (knobs.relief.y * smoothstep(.1, .4, i.form.x) - 1.6 * knobs.relief.x * smoothstep(.08, .4, -i.form.x)));
    base = saturate(base * base_map.Sample(uv).rgb * mat.color.rgb);
    base = lerp(base, .3, knobs.steps.z);
    float3 mr = mr_map.Sample(uv).rgb;
    float shine = lerp(knobs.shines[surface].x, knobs.shines[GOLD].x, i.form.z);
    float rough = clamp(lerp(mat.pbr.y * mr.g * exp2(1.5 * (1 - shine)), .7, knobs.steps.z), 0.045, 1);
    float metal = saturate(mat.pbr.x * mr.b) * (1 - knobs.steps.z);
    float ao = ao_map.Sample(uv).r * lerp(1, i.form.y * i.form.y, knobs.relief.z);

    float3 v = normalize(light.eye.xyz - i.world);
    float3 l = light.sun.xyz;
    float3 h = normalize(v + l);
    float nov = max(dot(n, v), 1e-4);
    float nol = saturate(dot(n, l));
    float noh = saturate(dot(n, h));
    float voh = saturate(dot(v, h));

    float a = rough * rough;
    float3 f0 = lerp(0.04, base, metal);
    float3 diffuse = base * (1 - metal);

    float depth = dot(i.world - light.eye.xyz, light.forward.xyz);
    float lit = shadow(i.world, geo, depth);
    float stroke = lerp(noise(i.local * float3(4, 2, 4)), noise(i.local * float3(9, 4, 9)) * .7 + noise(i.local * float3(28, 12, 28)) * .3, knobs.steps.y) - .5;

    float key = paint(dot(n, l), stroke * lerp(.35, .7, knobs.steps.y), width) * lit * lerp(1, i.form.y, knobs.relief.z);
    // Light bleeds warm where it turns into shadow, like in skin.
    float3 bleed = lerp(1, float3(1.15, .88, .8), 5 * key * (1 - key) * (1 - key));
    float3 f = f_schlick(voh, f0);
    float3 color = diffuse / PI * (1 - f) * light.sun_color.rgb * light.sun_color.w * bleed * key;
    color += d_ggx(noh, a) * v_smith(nov, nol, a) * f * light.sun_color.rgb * nol * lit;

    // A hard, bright glint, the way a painter dots a highlight on metal.
    float glint = smoothstep(.5, .62, pow(noh, lerp(120, 12, rough) / knobs.glints.y));
    color += f0 * light.sun_color.rgb * glint * nol * lit * lerp(.12, 1.1, metal) * knobs.glints.x;

    float3 fill = lerp(light.ground.rgb, light.sky.rgb, n.y * .5 + .5) * light.sky.w;
    float2 ab = env_brdf(nov, rough);
    color += (fill * diffuse + studio(reflect(-v, n), rough) * (f0 * ab.x + ab.y)) * ao;

    float grazing = 1 - saturate(dot(geo, v)) + stroke * .12;
    float edge = smoothstep(knobs.glints.z, knobs.glints.w, grazing) * smoothstep(.05, .3, dot(n, light.rim.xyz)) * smoothstep(.3, .8, ao);
    color += light.rim_color.rgb * (base * .9 + .22) * edge * knobs.relief.w;

    if (light.eye.w > 0.5 && depth <= light.splits.z) {
        float3 tint[3] = { float3(1, 0.3, 0.3), float3(0.3, 1, 0.3), float3(0.3, 0.3, 1) };
        color *= tint[cascade(depth)];
    }
    return float4(color, 1);
}

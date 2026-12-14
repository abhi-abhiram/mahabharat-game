#include "common.slang"

struct VsData {
    float4x4 view_proj;
    float4x4 model;
    float4x4 normal;
};

// Per frame. Must match Light in src/renderer.cpp.
struct Light {
    float4x4 cascades[3];
    float4 splits;     // xyz: view depth where each cascade ends, w: 1 / shadow map size
    float4 texel;      // xyz: world size of a shadow texel per cascade
    float4 sun;        // xyz: direction towards the sun
    float4 sun_color;  // rgb: sun irradiance
    float4 eye;        // xyz: camera position, w: env mip count
    float4 forward;    // xyz: camera forward
    float4 misc;       // x: sky light strength, y: show cascades
    float4 sh[9];
};

struct MaterialData {
    float4 color;
    float4 pbr;  // x: metal, y: rough, z: uv tile
};

[[vk::binding(0, 1)]] ConstantBuffer<VsData> vsd;
[[vk::binding(0, 3)]] ConstantBuffer<Light> light;
[[vk::binding(1, 3)]] ConstantBuffer<MaterialData> mat;

[[vk::binding(0, 2)]] Sampler2D base_map;
[[vk::binding(1, 2)]] Sampler2D normal_map;
[[vk::binding(2, 2)]] Sampler2D mr_map;
[[vk::binding(3, 2)]] Sampler2D ao_map;
[[vk::binding(4, 2)]] Sampler2D env_map;
[[vk::binding(5, 2)]] Sampler2DArrayShadow shadow_map;

struct VIn {
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
};

struct VOut {
    float4 pos : SV_Position;
    float3 world : WORLD;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
};

[shader("vertex")]
VOut vs(VIn v) {
    float4 world = mul(vsd.model, float4(v.pos, 1));
    VOut o;
    o.pos = mul(vsd.view_proj, world);
    o.world = world.xyz;
    o.normal = mul(vsd.normal, float4(v.normal, 0)).xyz;
    o.uv = v.uv;
    return o;
}

// Tangent frame from screen-space derivatives, so meshes don't need stored tangents.
float3 perturb(float3 n, float3 p, float2 uv, float3 tn) {
    float3 dp1 = ddx(p), dp2 = ddy(p);
    float2 duv1 = ddx(uv), duv2 = ddy(uv);
    float3 dp2perp = cross(dp2, n);
    float3 dp1perp = cross(n, dp1);
    float3 t = dp2perp * duv1.x + dp1perp * duv2.x;
    float3 b = dp2perp * duv1.y + dp1perp * duv2.y;
    float scale = rsqrt(max(max(dot(t, t), dot(b, b)), 1e-12));
    // glTF uv has v pointing down, so the bitangent flips.
    return normalize(t * scale * tn.x - b * scale * tn.y + n * tn.z);
}

float3 irradiance(float3 d) {
    float y[9] = {
        0.282095, 0.488603 * d.y, 0.488603 * d.z, 0.488603 * d.x,
        1.092548 * d.x * d.y, 1.092548 * d.y * d.z, 0.315392 * (3 * d.z * d.z - 1),
        1.092548 * d.x * d.z, 0.546274 * (d.x * d.x - d.y * d.y),
    };
    float3 e = 0;
    for (int k = 0; k < 9; k++)
        e += light.sh[k].rgb * y[k];
    return max(e, 0);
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

[shader("fragment")]
float4 fs(VOut i) : SV_Target {
    float2 uv = i.uv * mat.pbr.z;
    float3 geo = normalize(i.normal);
    float3 n = perturb(geo, i.world, uv, normal_map.Sample(uv).xyz * 2 - 1);

    float3 base = base_map.Sample(uv).rgb * mat.color.rgb;
    float3 mr = mr_map.Sample(uv).rgb;
    float rough = clamp(mat.pbr.y * mr.g, 0.045, 1);
    float metal = saturate(mat.pbr.x * mr.b);
    float ao = ao_map.Sample(uv).r;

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
    float3 f = f_schlick(voh, f0);
    float3 direct = (diffuse / PI * (1 - f) + d_ggx(noh, a) * v_smith(nov, nol, a) * f) * light.sun_color.rgb * nol * lit;

    float2 ab = env_brdf(nov, rough);
    float lod = rough * (light.eye.w - 3);
    float3 reflected = env_map.SampleLevel(equirect(reflect(-v, n)), lod).rgb;
    float3 ambient = (irradiance(n) * diffuse + reflected * (f0 * ab.x + ab.y)) * ao * light.misc.x;

    float3 color = direct + ambient;
    if (light.misc.y > 0.5 && depth <= light.splits.z) {
        float3 tint[3] = { float3(1, 0.3, 0.3), float3(0.3, 1, 0.3), float3(0.3, 0.3, 1) };
        color *= tint[cascade(depth)];
    }
    return float4(color, 1);
}

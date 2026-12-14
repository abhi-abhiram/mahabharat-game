// SDL GPU binding rules for SPIR-V: vertex uniforms live in set 1, fragment uniforms in set 3.

struct VsData {
    float4x4 view_proj;
    float4x4 model;
    float4x4 normal;
};

struct FsData {
    float4 color;
    float4 sun;
    float4 eye;
    float4 sky;
};

[[vk::binding(0, 1)]] ConstantBuffer<VsData> vsd;
[[vk::binding(0, 3)]] ConstantBuffer<FsData> fsd;

struct VIn {
    float3 pos : POSITION;
    float3 normal : NORMAL;
};

struct VOut {
    float4 pos : SV_Position;
    float3 world : WORLD;
    float3 normal : NORMAL;
};

[shader("vertex")]
VOut vs(VIn v) {
    float4 world = mul(vsd.model, float4(v.pos, 1));
    VOut o;
    o.pos = mul(vsd.view_proj, world);
    o.world = world.xyz;
    o.normal = mul(vsd.normal, float4(v.normal, 0)).xyz;
    return o;
}

float3 tonemap(float3 x) {
    return saturate((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14));
}

float checker(float3 world) {
    float2 cell = floor(world.xz / 2.0);
    return frac((cell.x + cell.y) * 0.5) * 2.0;
}

[shader("fragment")]
float4 fs(VOut i) : SV_Target {
    float3 n = normalize(i.normal);
    float3 l = normalize(fsd.sun.xyz);
    float3 v = normalize(fsd.eye.xyz - i.world);
    float3 h = normalize(l + v);

    float3 base = fsd.color.rgb;
    if (fsd.color.a > 0.5)
        base *= lerp(0.85, 1.0, checker(i.world));

    float3 sun_light = float3(1.0, 0.92, 0.80) * 3.0;
    float3 ground = float3(0.35, 0.28, 0.20);
    float3 ambient = lerp(ground, fsd.sky.rgb, n.y * 0.5 + 0.5) * 0.35;

    float diffuse = max(dot(n, l), 0.0);
    float spec = pow(max(dot(n, h), 0.0), 48.0) * 0.15 * step(0.0, diffuse);
    float3 color = base * (ambient + sun_light * diffuse) + sun_light * spec;

    float dist = length(fsd.eye.xyz - i.world);
    color = lerp(color, fsd.sky.rgb, 1.0 - exp(-dist * 0.003));

    return float4(pow(tonemap(color), 1.0 / 2.2), 1.0);
}

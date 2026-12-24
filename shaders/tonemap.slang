#include "common.slang"

struct ToneData {
    float4 params;  // x: exposure multiplier, y: contrast, z: saturation, w: glow strength
    float4 lens;    // x: color fringe, y: how dark the corners are
};

[[vk::binding(0, 3)]] ConstantBuffer<ToneData> tone;
[[vk::binding(0, 2)]] Sampler2D hdr;
[[vk::binding(1, 2)]] Sampler2D glow;

[shader("vertex")]
Fullscreen vs(uint id : SV_VulkanVertexID) {
    return fullscreen(id, 0);
}

// AgX (Blender's default view transform), polynomial fit by Benjamin Wrensch.
float3 agx_contrast(float3 x) {
    float3 x2 = x * x;
    float3 x4 = x2 * x2;
    return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}

float3 agx(float3 c) {
    const float3x3 inset = float3x3(
        0.842479062253094, 0.0423282422610123, 0.0423756549057051,
        0.0784335999999992, 0.878468636469772, 0.0784336,
        0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const float3x3 outset = float3x3(
        1.19687900512017, -0.0528968517574562, -0.0529716355144438,
        -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
        -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    const float min_ev = -12.47393, max_ev = 4.026069;
    c = mul(c, inset);
    c = clamp(log2(max(c, 1e-10)), min_ev, max_ev);
    c = (c - min_ev) / (max_ev - min_ev);
    c = pow(max(agx_contrast(c), 0), tone.params.y);
    c = lerp(dot(c, float3(.2126, .7152, .0722)), c, tone.params.z);
    return mul(c, outset);  // display-encoded, ready for an sRGB screen
}

[shader("fragment")]
float4 fs(Fullscreen i) : SV_Target {
    float2 split = (i.uv - .5) * tone.lens.x;
    float3 c = float3(hdr.SampleLevel(i.uv + split, 0).r, hdr.SampleLevel(i.uv, 0).g, hdr.SampleLevel(i.uv - split, 0).b);
    c += glow.SampleLevel(i.uv, 0).rgb * tone.params.w;
    float2 edge = i.uv * 2 - 1;
    float falloff = 1 - tone.lens.y * dot(edge, edge);
    // Just enough grain to keep the backdrop from banding.
    float grain = (hash(float3(i.pos.xy, 0)) - .5) * .008;
    return float4(saturate(agx(c * falloff * tone.params.x) + grain), 1);
}

#include "common.slang"

struct BloomData {
    float4 params;  // xy: texel size of src, z: 0 pick highlights, 1 shrink, 2 grow and add
};

[[vk::binding(0, 3)]] ConstantBuffer<BloomData> bloom;
[[vk::binding(0, 2)]] Sampler2D src;
[[vk::binding(1, 2)]] Sampler2D add;

[shader("vertex")]
Fullscreen vs(uint id : SV_VulkanVertexID) {
    return fullscreen(id, 0);
}

float3 at(float2 uv, float x, float y) {
    return src.SampleLevel(uv + float2(x, y) * bloom.params.xy, 0).rgb;
}

// The knee keeps the backdrop and lit skin out, so only gold, gems and edges glow.
float3 highlights(float3 c) {
    float peak = max(c.r, max(c.g, c.b));
    return c * smoothstep(.9, 2.2, peak) * min(1, 12 / max(peak, 1e-4));
}

float3 shrink(float2 uv) {
    float3 c = at(uv, 0, 0) * .125;
    c += (at(uv, -1, -1) + at(uv, 1, -1) + at(uv, -1, 1) + at(uv, 1, 1)) * .125;
    c += (at(uv, -2, 0) + at(uv, 2, 0) + at(uv, 0, -2) + at(uv, 0, 2)) * .0625;
    c += (at(uv, -2, -2) + at(uv, 2, -2) + at(uv, -2, 2) + at(uv, 2, 2)) * .03125;
    return c;
}

float3 grow(float2 uv) {
    float3 c = at(uv, 0, 0) * 4;
    c += (at(uv, -1, 0) + at(uv, 1, 0) + at(uv, 0, -1) + at(uv, 0, 1)) * 2;
    c += at(uv, -1, -1) + at(uv, 1, -1) + at(uv, -1, 1) + at(uv, 1, 1);
    return c / 16;
}

[shader("fragment")]
float4 fs(Fullscreen i) : SV_Target {
    if (bloom.params.z < .5)
        return float4(highlights(shrink(i.uv)), 1);
    if (bloom.params.z < 1.5)
        return float4(shrink(i.uv), 1);
    return float4(add.SampleLevel(i.uv, 0).rgb + grow(i.uv), 1);
}

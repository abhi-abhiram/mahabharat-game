#include "common.slang"

struct SkyData {
    float4x4 inv_view_proj;
    float4 eye;  // xyz: camera position, w: sky strength
};

[[vk::binding(0, 3)]] ConstantBuffer<SkyData> sky;
[[vk::binding(0, 2)]] Sampler2D env_map;

[shader("vertex")]
Fullscreen vs(uint id : SV_VulkanVertexID) {
    return fullscreen(id, 1);
}

[shader("fragment")]
float4 fs(Fullscreen i) : SV_Target {
    float2 ndc = i.uv * float2(2, -2) + float2(-1, 1);
    float4 far = mul(sky.inv_view_proj, float4(ndc, 1, 1));
    float3 dir = normalize(far.xyz / far.w - sky.eye.xyz);
    return float4(env_map.SampleLevel(equirect(dir), 0).rgb * sky.eye.w, 1);
}

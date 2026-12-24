#include "common.slang"

struct SkyData {
    float4x4 inv_view_proj;
    float4 eye;  // xyz: camera position
    float4 high;
    float4 glow;
    float4 low;
};

[[vk::binding(0, 3)]] ConstantBuffer<SkyData> sky;

[shader("vertex")]
Fullscreen vs(uint id : SV_VulkanVertexID) {
    return fullscreen(id, 1);
}

// A painted backdrop: a band of glow at the horizon, broken up by broad strokes.
[shader("fragment")]
float4 fs(Fullscreen i) : SV_Target {
    float2 ndc = i.uv * float2(2, -2) + float2(-1, 1);
    float4 far = mul(sky.inv_view_proj, float4(ndc, 1, 1));
    float3 dir = normalize(far.xyz / far.w - sky.eye.xyz);

    float3 p = dir * float3(2.2, 3.4, 2.2);
    float stroke = noise(p + 1.6 * noise(p * 2.1)) * .8 + noise(p * 4.3 + 3 * noise(p * 3)) * .2 - .5;
    float h = dir.y + stroke * .3;
    float3 color = h > .1 ? lerp(sky.glow.rgb, sky.high.rgb, smoothstep(.1, .62, h))
                          : lerp(sky.low.rgb, sky.glow.rgb, smoothstep(-.35, .1, h));
    return float4(color * (1 + stroke * .3), 1);
}

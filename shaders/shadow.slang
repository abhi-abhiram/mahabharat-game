#include "common.slang"

struct VsData {
    float4x4 view_proj;
    float4x4 model;
};

[[vk::binding(0, 1)]] ConstantBuffer<VsData> vsd;

struct VIn {
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
};

[shader("vertex")]
float4 vs(VIn v) : SV_Position {
    return mul(vsd.view_proj, mul(vsd.model, float4(v.pos, 1)));
}

[shader("fragment")]
void fs() {}

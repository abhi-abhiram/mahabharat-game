#include "common.slang"

struct ShadowVs {
    float4x4 view_proj;
    float4x4 model;
    float4 carve;  // x: depth of the carving
};

[[vk::binding(0, 1)]] ConstantBuffer<ShadowVs> vsd;

struct VIn {
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
    float3 color : COLOR;
    float3 old : OLD;
    float4 soft : SOFT;
    float4 form : FORM;
};

[shader("vertex")]
float4 vs(VIn v) : SV_Position {
    return mul(vsd.view_proj, mul(vsd.model, float4(carved(v.pos, v.soft, vsd.carve.x), 1)));
}

[shader("fragment")]
void fs() {}

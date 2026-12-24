struct ExampleVs {
    float4 move;  // xyz: added to the position
};

struct ExampleFs {
    float4 tint;
};

[[vk::binding(0, 1)]] ConstantBuffer<ExampleVs> place;
[[vk::binding(0, 3)]] ConstantBuffer<ExampleFs> paint;
[[vk::binding(0, 2)]] Sampler2D picture;

struct Varying {
    float4 pos : SV_Position;
    [[vk::location(0)]] float2 uv;
};

[shader("vertex")]
Varying vs([[vk::location(0)]] float3 pos, [[vk::location(1)]] float2 uv) {
    return {float4(pos + place.move.xyz, 1), uv};
}

[shader("fragment")]
float4 fs(Varying i) : SV_Target {
    return picture.Sample(i.uv) * paint.tint;
}

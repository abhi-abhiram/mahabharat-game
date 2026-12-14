// SDL GPU binding rules for SPIR-V:
//   vertex:   set 0 samplers, set 1 uniforms
//   fragment: set 2 samplers, set 3 uniforms

static const float PI = 3.14159265;

struct Fullscreen {
    float4 pos : SV_Position;
    float2 uv : UV;
};

// One triangle that covers the screen; uv has (0, 0) at the top left.
Fullscreen fullscreen(uint id, float z) {
    float2 uv = float2((id << 1) & 2, id & 2);
    Fullscreen o;
    o.pos = float4(uv * float2(2, -2) + float2(-1, 1), z, 1);
    o.uv = uv;
    return o;
}

// Must match equirect() in src/sky.cpp.
float2 equirect(float3 d) {
    return float2(atan2(d.x, -d.z) / (2 * PI) + 0.5, acos(clamp(d.y, -1, 1)) / PI);
}

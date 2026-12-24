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

float hash(float3 p) {
    p = frac(p * .1031);
    p += dot(p, p.zyx + 31.32);
    return frac((p.x + p.y) * p.z);
}

float noise(float3 p) {
    float3 i = floor(p), t = frac(p);
    t = t * t * (3 - 2 * t);
    float4 near = float4(hash(i), hash(i + float3(1, 0, 0)), hash(i + float3(0, 1, 0)), hash(i + float3(1, 1, 0)));
    float4 far = float4(hash(i + float3(0, 0, 1)), hash(i + float3(1, 0, 1)), hash(i + float3(0, 1, 1)), hash(i + 1));
    float4 z = lerp(near, far, t.z);
    float2 y = lerp(z.xy, z.zw, t.y);
    return lerp(y.x, y.y, t.x);
}

// Deepens or irons out the carving. `soft` holds the smooth shape's normal and the height of the carving on it.
float3 carved(float3 pos, float4 soft, float depth) {
    return pos + soft.xyz * soft.w * (depth - 1);
}

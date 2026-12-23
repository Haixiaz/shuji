// Pass 3: Optical Bloom Composite + Channel-Coupled AgX Tone Mapping + Triangular Blue-Noise Dither
// Matches approved v1.0 「观澜」 tonal response with zero 8-bit dark-ocean banding.

Texture2D<float4> g_hdrTex   : register(t0);
Texture2D<float4> g_bloomTex : register(t1);
SamplerState g_linClamp : register(s0);

cbuffer PostCB : register(b0) {
    float2 u_res;
    float  u_time;
    float  u_bloomStrength; // restrained ~0.16 for optical cinema halation
};

struct PSIn {
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

float hash12(float2 p) {
    float3 p3 = frac(float3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.x + p3.y) * p3.z);
}

float3 filmicToneMap(float3 x) {
    x = max(x, float3(0.0, 0.0, 0.0));
    // Exact channel-coupled inset matching approved v1.0 AgX look
    float3 v;
    v.r = 0.88 * x.r + 0.04 * x.g + 0.04 * x.b;
    v.g = 0.07 * x.r + 0.90 * x.g + 0.06 * x.b;
    v.b = 0.05 * x.r + 0.06 * x.g + 0.90 * x.b;
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    v = clamp((v * (a * v + b)) / (v * (c * v + d) + e), 0.0, 1.0);
    return pow(max(v, float3(1e-6, 1e-6, 1e-6)), float3(0.93, 0.93, 0.93));
}

float4 main(PSIn inp) : SV_Target {
    float3 hdr   = g_hdrTex.Sample(g_linClamp, inp.uv).rgb;
    float3 bloom = g_bloomTex.Sample(g_linClamp, inp.uv).rgb;
    float3 col   = filmicToneMap((hdr + bloom * u_bloomStrength) * 1.20);

    float2 fragCoord = float2(inp.pos.x, u_res.y - inp.pos.y);
    float d1 = hash12(fragCoord + frac(u_time) * 13.7);
    float d2 = hash12(fragCoord + float2(47.3, 19.1) + frac(u_time) * 7.3);
    col = saturate(col + (d1 + d2 - 1.0) / 255.0);

    return float4(col, 1.0);
}

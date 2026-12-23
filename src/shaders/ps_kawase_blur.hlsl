// Pass 2b: Dual-Kawase Optical Bloom Filter (Downsample / Upsample)

Texture2D<float4> g_srcTex : register(t0);
SamplerState g_linClamp : register(s0);

cbuffer BlurCB : register(b0) {
    float2 u_texelSize; // 1.0 / srcWidth, 1.0 / srcHeight
    float  u_spread;    // 1.0 for downsample, 1.6 for upsample
    float  u_pad;
};

struct PSIn {
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

float4 main(PSIn inp) : SV_Target {
    float2 o = u_texelSize * u_spread;
    float3 sum = g_srcTex.Sample(g_linClamp, inp.uv).rgb * 0.28;
    sum += g_srcTex.Sample(g_linClamp, inp.uv + float2(-o.x, -o.y)).rgb * 0.18;
    sum += g_srcTex.Sample(g_linClamp, inp.uv + float2( o.x, -o.y)).rgb * 0.18;
    sum += g_srcTex.Sample(g_linClamp, inp.uv + float2(-o.x,  o.y)).rgb * 0.18;
    sum += g_srcTex.Sample(g_linClamp, inp.uv + float2( o.x,  o.y)).rgb * 0.18;
    return float4(sum, 1.0);
}

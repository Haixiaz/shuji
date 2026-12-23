// Pass 2a: Restrained HDR Optical Highlight Extraction (Half-Res)
// Extracts only crisp zenith star / horizon diamond peaks (> 0.95) for subtle lens halation.

Texture2D<float4> g_hdrTex : register(t0);
SamplerState g_linClamp : register(s0);

struct PSIn {
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

float4 main(PSIn inp) : SV_Target {
    float3 c = g_hdrTex.Sample(g_linClamp, inp.uv).rgb;
    float lum = dot(c, float3(0.2126, 0.7152, 0.0722));
    float threshold = 0.95;
    float knee = 0.45;
    float soft = clamp(lum - threshold + knee, 0.0, 2.0 * knee);
    soft = (soft * soft) / (4.0 * knee + 1e-5);
    float contrib = max(soft, lum - threshold) / max(lum, 1e-5);
    // Clamp fireflies to keep bloom silky and zero plastic blowout
    float3 outCol = min(c * contrib, float3(3.2, 3.2, 3.2));
    return float4(max(outCol, float3(0.0, 0.0, 0.0)), 1.0);
}

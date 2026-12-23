// Fullscreen Triangle Vertex Shader — Pure HLSL SM 5.0
// Zero vertex buffer required; generates clip-space fullscreen triangle from SV_VertexID.

struct VSOut {
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

VSOut main(uint vid : SV_VertexID) {
    VSOut o;
    // vid 0 -> (-1, -1), vid 1 -> (-1, 3), vid 2 -> (3, -1)
    float2 uv = float2((vid << 1) & 2, vid & 2);
    o.uv = float2(uv.x, 1.0 - uv.y); // D3D top-left texture UV (0,0 top-left, 1,1 bottom-right)
    o.pos = float4(uv * 2.0 - 1.0, 0.0, 1.0);
    return o;
}

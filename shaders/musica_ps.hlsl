struct V { float4 pos : SV_Position; float2 q : TEXCOORD0; nointerpolation float2 h : TEXCOORD1; float4 col : COLOR0; };
float4 main(V i) : SV_Target {
    float2 d = abs(i.q) - i.h + i.h.x; float a = saturate(.5 - (length(max(d, 0)) + min(max(d.x, d.y), 0) - i.h.x)) * i.col.a;
    return float4(i.col.rgb * a, a);
}

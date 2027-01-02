#include "capa.hlsli"
struct F { float4 pos : SV_Position; float2 q : TEXCOORD0; float4 col : COLOR0; };
float4 main(F i) : SV_Target { float a = saturate(i.q.y - abs(i.q.x) + .5) * i.col.a; return float4(i.col.rgb * a, a * R1.w); }

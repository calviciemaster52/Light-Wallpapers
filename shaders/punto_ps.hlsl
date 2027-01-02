#include "comun.hlsli"
struct V { float4 pos : SV_Position; float2 q : TEXCOORD0; float3 col : COLOR0; };
float4 main(V i) : SV_Target {
    float d = saturate(1 - dot(i.q, i.q));
    return float4(Luz(i.col * d * d), 1);
}

#include "comun.hlsli"
Texture2D<float3> tGal : register(t0); SamplerState sC : register(s0);
float4 main(P i) : SV_Target { return float4(dither(tGal.SampleLevel(sC, i.uv, 0), i.pos.xy), 1); }

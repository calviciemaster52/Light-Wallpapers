#include "comun.hlsli"
// Lo que había antes, cada vez más transparente, mientras aparece el fondo nuevo.
Texture2D<float4> I : register(t0); SamplerState S : register(s0);
float4 main(P i) : SV_Target { return float4(I.SampleLevel(S, i.uv, 0).rgb * O.x, O.x); }

// «Personalizar»: el fondo ya dibujado se voltea, se acerca, se gira o se mueve. Lo que quede fuera lleva el color elegido.
cbuffer Filtro : register(b2) { float4 P; float4 P2; float4 K; float4 S; float4 X; float4 Y; float4 Z; };      // P: centro y volteos; P2: zoom, coseno, seno, qué hacer fuera (0 color, 1 espejo, 2 repetir)
Texture2D<float4> C0 : register(t0); SamplerState S0 : register(s0);
float4 main(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
    float a = S.x / S.y; float2 v = (uv - P.xy) * float2(a, 1); v = float2(v.x * P2.y + v.y * P2.z, v.y * P2.y - v.x * P2.z) / P2.x / float2(a, 1) * P.zw + .5;
    if (P2.w > 1.5) v = frac(v); else if (P2.w > .5) v = abs(frac(v * .5 + .5) * 2 - 1) * -1 + 1; float2 e = min(v, 1 - v) * S.xy * P2.x; float k = saturate(min(e.x, e.y) + .5);
    return float4(lerp(K.rgb, C0.SampleLevel(S0, v, 0).rgb, k), 1);
}

#include "comun.hlsli"
// Fondo difuminado para rellenar los lados cuando la imagen no tiene la forma de la pantalla.
Texture2D<float3> I : register(t0); SamplerState S : register(s0);
static const float2 TAM = float2(64, 36);
#ifdef FRANJAS
float4 main(P i) : SV_Target {      // amplía con una curva suave: con 4 lecturas no se ven los cuadros
    float2 p = i.uv * TAM - .5, c = floor(p), f = p - c, g = 1 - f;
    float2 w0 = g * g * g / 6, w1 = (4 - 6 * f * f + 3 * f * f * f) / 6, w3 = f * f * f / 6, w2 = 1 - w0 - w1 - w3;
    float2 s0 = w0 + w1, s1 = w2 + w3, a = (c - .5 + w1 / s0) / TAM, b = (c + 1.5 + w3 / s1) / TAM;
    float3 r = (I.SampleLevel(S, a, 0) * s0.x + I.SampleLevel(S, float2(b.x, a.y), 0) * s1.x) * s0.y + (I.SampleLevel(S, float2(a.x, b.y), 0) * s0.x + I.SampleLevel(S, b, 0) * s1.x) * s1.y;
    return float4(ruido(r * .62, i.pos.xy), 1);
}
#else
float4 main(P i) : SV_Target {
    float3 r = 0; float n = 0;
    [unroll] for (int y = -3; y <= 3; y++) [unroll] for (int x = -3; x <= 3; x++) { float w = exp(-(x * x + y * y) / 7.0); r += w * I.SampleLevel(S, i.uv + float2(x, y) * 1.4 / TAM, 0); n += w; }
    return float4(r / n, 1);
}
#endif

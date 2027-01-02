#include "comun.hlsli"
// Sirve para vídeo (NV12) y, con IMAGEN, para una foto. ESCALAR: nitidez al cambiar de tamaño. REDUCIR: miniatura para el fondo difuminado.
SamplerState S : register(s0);
#ifdef IMAGEN
Texture2D<float4> I : register(t0);
#define L float3
#define LEE(p) I.SampleLevel(S, p, 0).rgb
#else
Texture2DArray<float>  Y : register(t0);
Texture2DArray<float2> C : register(t1);
#define L float
#define LEE(p) Y.SampleLevel(S, float3(p, 0), 0)
#endif
#ifdef ESCALAR
// Catmull-Rom con 9 lecturas: más nítido que el lineal cuando la imagen no es del tamaño de la pantalla.
L Luma(float2 uv) {
    float2 sz = LIM.zw, p = uv * sz, c = floor(p - .5) + .5, f = p - c;
    float2 w0 = f * (-.5 + f * (1 - .5 * f)), w1 = 1 + f * f * (-2.5 + 1.5 * f);
    float2 w2 = f * (.5 + f * (2 - 1.5 * f)), w3 = f * f * (-.5 + .5 * f), w12 = w1 + w2;
    float2 a = (c - 1) / sz, b = (c + w2 / w12) / sz, d = (c + 2) / sz;
    a = min(a, LIM.xy); b = min(b, LIM.xy); d = min(d, LIM.xy);
    L r = 0;
    r += w0.y  * (LEE(float2(a.x, a.y)) * w0.x + LEE(float2(b.x, a.y)) * w12.x + LEE(float2(d.x, a.y)) * w3.x);
    r += w12.y * (LEE(float2(a.x, b.y)) * w0.x + LEE(float2(b.x, b.y)) * w12.x + LEE(float2(d.x, b.y)) * w3.x);
    r += w3.y  * (LEE(float2(a.x, d.y)) * w0.x + LEE(float2(b.x, d.y)) * w12.x + LEE(float2(d.x, d.y)) * w3.x);
    return r;
}
#elif defined(REDUCIR)
L Luma(float2 uv) {
    L r = 0; [unroll] for (int k = 0; k < 16; k++) r += LEE(min(uv + (float2(k % 4, k / 4) - 1.5) / 4 * UV.xy / T.zw, LIM.xy));
    return r / 16;
}
#else
L Luma(float2 uv) { return LEE(uv); }
#endif
float4 main(P i) : SV_Target {
    float2 uv = min(i.uv * UV.xy + UV.zw, LIM.xy);
#ifdef IMAGEN
    return float4(saturate(Color(Luma(uv))), 1);
#else
    return float4(saturate(Color(float3(Luma(uv), C.SampleLevel(S, float3(uv, 0), 0)))), 1);
#endif
}

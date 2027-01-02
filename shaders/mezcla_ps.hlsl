// Pone una capa ya terminada sobre lo que hay debajo: fusión, opacidad, máscara y recorte.
cbuffer Filtro : register(b2) { float4 P; float4 P2; float4 K; float4 S; float4 X; float4 Y; float4 Z; };      // P: fusión, opacidad, forma de la máscara, recorte; P2: difuminado, al revés, proporción; K: giro; X: máscara
Texture2D<float4> C0 : register(t0); Texture2D<float4> C1 : register(t1); Texture2D<float4> C2 : register(t2); Texture2D<float4> C3 : register(t3); SamplerState S0 : register(s0);
float Lum(float3 c) { return dot(c, float3(.3, .59, .11)); } float3 Clip(float3 c) { float l = Lum(c), n = min(c.r, min(c.g, c.b)), x = max(c.r, max(c.g, c.b)); if (n < 0) c = l + (c - l) * l / (l - n); if (x > 1) c = l + (c - l) * (1 - l) / (x - l); return c; }
float3 SetLum(float3 c, float l) { return Clip(c + l - Lum(c)); } float Sat(float3 c) { return max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b)); } float3 SetSat(float3 c, float s) { float n = min(c.r, min(c.g, c.b)), x = max(c.r, max(c.g, c.b)); return x > n ? (c - n) * s / (x - n) : 0; }
float3 Mez(float3 b, float3 s, uint m) {
    if (m == 4) return b < .5 ? 2 * b * s : 1 - 2 * (1 - b) * (1 - s); if (m == 5) return s < .5 ? b - (1 - 2 * s) * b * (1 - b) : b + (2 * s - 1) * ((b < .25 ? ((16 * b - 12) * b + 4) * b : sqrt(b)) - b); if (m == 6) return s < .5 ? 2 * b * s : 1 - 2 * (1 - b) * (1 - s);
    if (m == 7) return min(b, s); if (m == 8) return max(b, s); if (m == 9) return abs(b - s); if (m == 10) return b + s - 2 * b * s; if (m == 11) return s >= .999 ? 1 : min(1, b / (1 - s)); if (m == 12) return s <= .001 ? 0 : 1 - min(1, (1 - b) / s);
    if (m == 13) return SetLum(SetSat(s, Sat(b)), Lum(b)); if (m == 14) return SetLum(s, Lum(b)); return SetLum(b, Lum(s));
}
float4 main(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
    float4 s = C0.SampleLevel(S0, uv, 0); float k = P.y; uint m = (uint)P.x, f = (uint)P.z;
    if (f == 1) k *= lerp(C2.SampleLevel(S0, uv, 0).r, 1 - C2.SampleLevel(S0, uv, 0).r, P2.y);
    else if (f > 1) { float2 v = (uv - X.xy) * float2(P2.z, 1); v = float2(v.x * K.x + v.y * K.y, v.y * K.x - v.x * K.y) / X.zw; float e = max(P2.x, .003), d = f == 2 ? length(v) : f == 3 ? max(abs(v.x), abs(v.y)) : v.y * .5 + .5, q = f == 4 ? saturate(d) : smoothstep(1, 1 - e, d); k *= lerp(q, 1 - q, P2.y); }
    if (P.w > .5) k *= C3.SampleLevel(S0, uv, 0).a; s *= k; if (m == 1) s.a = 0; if (m < 4) return s;
    float3 b = C1.SampleLevel(S0, uv, 0).rgb; return float4(lerp(b, saturate(Mez(b, saturate(s.rgb / max(s.a, 1e-4)), m)), s.a), 1);
}

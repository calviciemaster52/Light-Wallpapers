#include "capa.hlsli"
// Emisor: cada partícula se calcula entera a partir de su número y de la hora. No hay nada que recordar ni que mover en memoria.
struct F { float4 pos : SV_Position; float2 q : TEXCOORD0; float4 col : COLOR0; nointerpolation float2 h : TEXCOORD1; };
static const float2 C6[6] = {{-1,-1},{1,-1},{-1,1},{-1,1},{1,-1},{1,1}};
F main(uint id : SV_VertexID) {
    float n = id / 6, t = E3.z * max(Q.z, .02) / E2.x + h1(n * 1.31 + .7) + 8, u = frac(t), k = floor(t); float a = h2(float2(n, k + .13)), b = h2(float2(n + 311.7, k + 5.1)), c = h2(float2(n + 71.3, k * 1.7 + 9.3)), e = h2(float2(n + 911.1, k + 2.9)), f = h2(float2(n + 17.9, k * 2.3 + 7.7)), life = u * E2.x;
    uint z = (uint)E3.y; float2 o = E5.xy, p0 = 0; if (z == 0) p0 = float2(a, b) * float2(1.2, 1.2) - .1 - R0.xy; else if (z == 2) p0 = float2((a - .5) * o.x, 0); else if (z == 3) p0 = float2(cos(a * 6.283), sin(a * 6.283) * 1.7778) * sqrt(b) * o.x * .5; else if (z == 4) p0 = float2(cos(a * 6.283), sin(a * 6.283) * 1.7778) * o.x * .5; else if (z == 5) p0 = (float2(a, b) - .5) * o;
    float w = E3.w + (c - .5) * 6.28318 * E2.y; float2 v = float2(cos(w) * .5625, sin(w)) * (.10 + .16 * e); float2 p = R0.xy + p0 + v * life + float2(0, E2.z * .06 * life * life);
    p += E2.w * .07 * float2(sin(life * (1.3 + a) + b * 6.283) + .5 * sin(life * 3.1 + c * 9), cos(life * (1.1 + b) + a * 6.283) + .5 * cos(life * 2.7 + e * 9)) * saturate(life); float2 g = M.xy * float2(.5, -.5) + .5 - p; float l = length(g * float2(1.7778, 1)); p += g * E3.x * M.z * exp(-l * l * 9) * .8;
    float r = E0.y * .012 * Cv.w * lerp(1, E1.z, u) * (.55 + .9 * f) * (1 + .6 * Tin2.w * A.x), y = E1.w * life * (a > .5 ? 1.5 : -1.5) + (abs(E1.w) > .01 ? b * 6.283 : 0); if (Q.x == 8) y = atan2(v.y + E2.z * .12 * life, v.x * 1.7778); float2 q = C6[id % 6], m = q * r * (Q.x == 8 ? float2(4, .5) : 1); float cs, sn; sincos(y, sn, cs); m = float2(m.x * cs - m.y * sn, m.x * sn + m.y * cs);
    float fade = saturate(r / .8); F x; x.pos = float4((Cv.xy + p * Cv.zw + m) / T.zw * float2(2, -2) + float2(-1, 1), 0, 1); x.q = q; x.h = float2(Q.x, E0.w); x.col = float4(lerp(Tin.rgb, Tin2.rgb, smoothstep(0, 1, u)), Tin.a * fade * smoothstep(0, .08, u) * smoothstep(1, .65, u)); return x;
}

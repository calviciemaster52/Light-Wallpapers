#include "capa.hlsli"
struct F { float4 pos : SV_Position; float2 q : TEXCOORD0; float4 col : COLOR0; nointerpolation float2 h : TEXCOORD1; };
static const float2 K[6] = {{-1,-1},{1,-1},{-1,1},{-1,1},{1,-1},{1,1}};
// 0 nieve, 1 lluvia, 2 chispas, 3 luciérnagas, 4 pétalos, 5 estrellas, 6 burbujas, 7 polvo
static const float4 J[8] = {{.0065, 0, .065, .020}, {.0011, .03, 1.15, 0}, {.0030, .01, -.17, .035}, {.0070, .004, -.006, .060}, {.0130, .05, .075, .050}, {.0026, .0015, 0, 0}, {.0150, 0, -.070, .018}, {.0024, .012, -.006, .025}};   // tamaño, velocidad y vaivén
static const float4 L[8] = {{1, 0, .95, 0}, {24, 0, .40, 0}, {1, 4, 1, 1}, {1, 1, 1, 1}, {.62, 0, .95, 0}, {1, 1.4, 1, 1}, {1, 0, .75, 0}, {1, .7, .7, 1}};      // alargado, parpadeo, opacidad y si es luz
F main(uint id : SV_VertexID) {
    uint s = (uint)Q.x; float n = id / 6; float2 k = K[id % 6]; float4 j = J[s], l = L[s]; float a = h1(n * 1.17 + .3), b = h1(n * 2.31 + 7.7), c = h1(n * .73 + 3.1), e = h1(n * 3.9 + 1.9), z = lerp(.4, 1, c * c), t = T.x * Q.z;
    float2 v = float2(j.y * R1.x - j.z * R1.y, j.y * R1.y + j.z * R1.x) * float2(.5625, 1), p = float2(a, b) + v * t * z / 1.2; p.x += j.w * sin(t * (.5 + e) + a * 6.283) * .8; p.y += j.w * .4 * sin(t * (.4 + a) + e * 6.283); p = frac(p) * 1.2 - .1;
    float r = j.x * R0.z * z * Cv.w * (1 + .5 * Tin2.w * A.x), fade = saturate(r / .8); r = max(r, .8); float w = s == 1 ? atan2(-v.x * 1.777778, v.y) : s == 4 ? t * (e - .5) * 2.4 + a * 6.283 : 0; float2 u = float2(k.x, k.y * l.x) * r; if (s == 4) u.x *= .35 + .65 * abs(cos(t * (.6 + b) + b * 6));
    float2 o = Cv.xy + p * Cv.zw + float2(M.x, -M.y) * M.z * N.z * z * .05 * Cv.w + float2(u.x * cos(w) - u.y * sin(w), u.x * sin(w) + u.y * cos(w)); F f; f.pos = float4(o / T.zw * float2(2, -2) + float2(-1, 1), 0, 1); f.q = k; f.h = float2(s, l.w);
    float g = l.y > 0 ? pow(.5 + .5 * sin(t * l.y * (.7 + e) + b * 6.283), 1.6) * .9 + .1 : 1; f.col = float4(lerp(Tin.rgb, Tin2.rgb, e), Tin.a * l.z * g * fade * (.45 + .55 * z) * (1 + l.w * Tin2.w * A.x)); return f;
}

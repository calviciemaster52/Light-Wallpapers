#include "capa.hlsli"
// Objetos 3D de alambre: una malla calculada punto a punto, con sus líneas de grosor real y la profundidad en el color.
struct F { float4 pos : SV_Position; float2 q : TEXCOORD0; float4 col : COLOR0; };
static const float2 C6[6] = {{0,-1},{1,-1},{0,1},{0,1},{1,-1},{1,1}};
float3 S3(float2 p) {
    float u = p.x * 6.283185, v = p.y, s = E3.z * Q.z; uint k = (uint)Q.x;
    if (k == 0) { float f = v * 3.14159; float r = 1 + .10 * sin(u * 3 + s) * sin(f * 4 + s * .7) * (1 + 3 * Tin2.w * A.x); return r * float3(sin(f) * cos(u), cos(f), sin(f) * sin(u)); }
    if (k == 1) { float f = v * 6.283185; return float3((.72 + .3 * cos(f)) * cos(u), .3 * sin(f), (.72 + .3 * cos(f)) * sin(u)); }
    if (k == 2) { float f = v * 4; float2 q = p.x * 4 % 1 * 2 - 1; uint e = (uint)min(3, p.x * 4); float2 c = e == 0 ? float2(q.x, -1) : e == 1 ? float2(1, q.x) : e == 2 ? float2(-q.x, 1) : float2(-1, -q.x); return float3(c.x, v * 2 - 1, c.y) * .62; }
    if (k == 3) { float a = u * 2, r = .62 + .25 * cos(3 * u), f = v * 6.283185; float3 c = float3(r * cos(a), .3 * sin(3 * u), r * sin(a)); return c + .11 * float3(cos(f) * cos(a), sin(f), cos(f) * sin(a)); }
    if (k == 4) { float a = v * 12.566 + s * .3; float x = p.x * 2 - 1; return float3(cos(a) * .42 * x, v * 2 - 1, sin(a) * .42 * x); }
    if (k == 5) { float x = p.x * 2 - 1, z = v * 2 - 1; float h = .16 * sin(x * 4 + s) * cos(z * 3 - s * .7) + .09 * sin(x * 9 - s * 1.3 + z * 5) + .2 * A.x * Tin2.w * exp(-(x * x + z * z) * 4); return float3(x * 1.5, h, z * 1.5); }
    if (k == 6) return float3((1 - v) * .75 * cos(u), v * -1.7 + .85, (1 - v) * .75 * sin(u));
    if (k == 7) { float r = v < .3 ? v / .3 : 1 - (v - .3) / .7; float a = floor(p.x * 8 + .5) / 8 * 6.283185; return float3(r * .8 * cos(a), v < .3 ? .62 : .62 - (v - .3) * 2, r * .8 * sin(a)) * float3(1, -1, 1) * float3(1, -1, 1); }
    if (k == 8) { float f = v * 3.14159, r = .35 + .6 * abs(sin(u * 2.5)) * sin(f); return float3(r * sin(f) * cos(u), cos(f) * .55 * r, r * sin(f) * sin(u)); }
    if (k == 9) { float a = v * 15.7, r = .06 + .05 * a; float3 c = float3(r * .75 * cos(a), .7 - a * .09, r * .75 * sin(a)); return c + r * .5 * float3(cos(u) * cos(a), sin(u), cos(u) * sin(a)); }
    if (k == 10) { float w = (v - .5) * .7; return float3((.75 + w * cos(u / 2)) * cos(u), w * sin(u / 2), (.75 + w * cos(u / 2)) * sin(u)); }
    float r = v * 1.4; return float3(r * cos(u), .22 * sin(r * 9 - s * 3) / (1 + r * 1.5) * (1 + 2 * Tin2.w * A.x), r * sin(u));
}
float4 Ve(float3 p) {
    float s, c; float a = E3.z * E1.w + E5.w; sincos(a, s, c); p = float3(p.x * c + p.z * s, p.y, p.z * c - p.x * s); sincos(E5.z, s, c); p = float3(p.x, p.y * c - p.z * s, p.y * s + p.z * c); sincos(E3.w, s, c); p.xy = float2(p.x * c - p.y * s, p.x * s + p.y * c);
    float w = 3.2 + p.z; return float4(Cv.xy + (R0.xy + p.xy * float2(.5625, -1) * E0.y * .30 * 3.2 / max(w, .3)) * Cv.zw, p.z, w);
}
F main(uint id : SV_VertexID) {
    uint g = (uint)R0.z, cell = id / 12, e = id / 6 % 2; float2 a = float2(cell % g, cell / g), b = a + (e ? float2(0, 1) : float2(1, 0)); float n = g; bool open = Q.x == 5 || Q.x == 4; float4 p = Ve(S3(a / n)), q = Ve(S3(b / n)); float2 c = C6[id % 6], d = q.xy - p.xy; float l = length(d); d = l > 1e-3 ? d / l : float2(1, 0);
    float w = max(.55, (.25 + E0.z * 5) * Cv.w / 1080 * 3.2 / max(p.w, .3)); float2 o = lerp(p.xy, q.xy, c.x) + float2(-d.y, d.x) * c.y * (w + .7) ; float z = lerp(p.z, q.z, c.x), k = saturate(.5 - z * .55); F f; f.pos = float4(o / T.zw * float2(2, -2) + float2(-1, 1), 0, 1); f.q = float2(c.y * (w + .7), w); f.col = float4(lerp(Tin2.rgb, Tin.rgb, k), Tin.a * lerp(1, .12 + .88 * k * k, Q.y) * (l > Cv.w * .8 ? 0 : 1)); return f;
}

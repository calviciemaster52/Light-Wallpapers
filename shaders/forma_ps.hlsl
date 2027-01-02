#include "capa.hlsli"
// Formas geométricas por distancia al borde: nítidas a cualquier tamaño. p va de -1 a 1 dentro de su caja.
float Poli(float2 p, float n) { float a = atan2(p.x, -p.y), w = 6.28318 / n; return cos(floor(.5 + a / w) * w - a) * length(p) - cos(w / 2); }
float4 main(V i) : SV_Target {
    float m = min(R0.z, R0.w), d; float2 p = i.px / R0.zw; uint k = (uint)Q.x; float r = E1.y;
    [branch] if (k == 0) { float2 q = abs(i.px) - R0.zw + r * m; d = length(max(q, 0)) + min(max(q.x, q.y), 0) - r * m; }
    else if (k == 1) { float l = length(p); d = (l - 1) * l / max(length(p / R0.zw), 1e-5); }
    else if (k == 2) d = Poli(p, floor(E1.x)) * m;
    else if (k == 3) { float n = floor(E1.x), w = 3.14159 / n, a = atan2(p.x, -p.y); a = abs(frac(a / (2 * w) + .5) - .5) * 2 * w; float2 q = length(p) * float2(cos(a), sin(a)), v = lerp(.38, .8, r) * float2(cos(w), sin(w)), e = v - float2(1, 0), b = q - float2(1, 0); d = (e.x * b.y - e.y * b.x) / length(e) * -m; }
    else if (k == 4) d = abs(length(p) - .8) * m - (.03 + .34 * r) * m;
    else if (k == 5) { float2 q = float2(abs(p.x) * .605, (1 - p.y) * .552), e = q - float2(.25, .75), b = q - float2(0, 1), g = q - .5 * max(q.x + q.y, 0); d = q.x + q.y > 1 ? length(e) - .35355 : sqrt(min(dot(b, b), dot(g, g))) * (q.x > q.y ? 1 : -1); d *= m * 1.6; }
    else if (k == 6) { float2 q = abs(p); q = q.x < q.y ? q.yx : q; float w = .15 + .5 * r; float2 a = q - float2(1, w); float2 b = float2(w - q.x, w - q.x); d = max(max(a.x, a.y), -999) * m; }
    else if (k == 7) { float o = lerp(.15, .8, r); d = max(length(p) - 1, .98 - length(p - float2(o, -o * .35))) * m; }
    else if (k == 8) { float2 q = float2(p.x, p.y + .05); float t2 = saturate((q.y + 1) / 1.35); float w = .62 * pow(t2, 1.35); d = (q.y > .32 ? length(q - float2(0, .32)) - .62 : max(abs(q.x) - w, -1.05 - q.y)) * m; }
    else if (k == 9) { float a = atan2(p.x, -p.y) / 6.28318; a = a < 0 ? a + 1 : a; float w = .05 + .28 * r, l = abs(length(p) - (1 - w)) - w, e = E0.x; float2 z = float2(sin(e * 6.28318), -cos(e * 6.28318)) * (1 - w); d = (a <= e ? l : min(length(p - z), length(p - float2(0, -(1 - w)))) - w) * m; }
    else if (k == 10) { float w = .04 + .3 * r; d = (abs(p.y - sin(p.x * 3.14159 * floor(E1.x) * .5 + E3.z * Q.z * 2) * (1 - w * 1.6)) - w) * m * .55; d = max(d, (abs(p.x) - 1) * m); }
    else { float2 q = float2(p.x, abs(p.y)); float w = .16 + .3 * r; float h = max(q.y - w, max(-1 - q.x, q.x - .2)), t2 = max(q.x - 1 + q.y * .8, .15 - q.x); t2 = max((q.x + q.y * .85 - 1) * .76, .1 - q.x); d = min(h, t2) * m; }
    float soft = .75 + E0.w * m * .9, w = E0.z * m * (k == 10 ? .12 : .45), a = saturate(.5 - d / soft + (E0.w > 0 ? -.5 * E0.w : 0)); float3 c = lerp(Tin.rgb, Tin2.rgb, saturate(p.y * .5 + .5)); float f = a * Q.y; float3 o = c * f;
    if (w > .01) { float e = saturate(.5 - (abs(d + w * .5) - w * .5) / soft); o = lerp(o, E4.rgb, e); f = lerp(f, 1, e); } f *= Tin.a; o *= Tin.a; return float4(o, f * R1.w);
}

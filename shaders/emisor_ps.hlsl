#include "capa.hlsli"
struct F { float4 pos : SV_Position; float2 q : TEXCOORD0; float4 col : COLOR0; nointerpolation float2 h : TEXCOORD1; };
float4 main(F i) : SV_Target {
    float2 q = i.q; float r = length(q), a = 0, s = .04 + i.h.y * .7; uint k = (uint)i.h.x; float an = atan2(q.y, q.x);
    [branch] if (k == 0) { a = saturate(1 - r * r); a = lerp(smoothstep(0, .5, a), a * a * a, i.h.y); } else if (k == 1) a = smoothstep(1, 1 - s, r);
    else if (k == 2) { float w = .62832, b = abs(frac((an + 1.5708) / (2 * w) + .5) - .5) * 2 * w; float2 p = r * float2(cos(b), sin(b)), v = .42 * float2(cos(w), sin(w)) - float2(1, 0), d = p - float2(1, 0); a = smoothstep(0, s * .5, (v.x * d.y - v.y * d.x) / length(v)); }
    else if (k == 3) a = saturate(.05 / (abs(q.x * q.y) * 7 + .05) * smoothstep(1, .1, r)) + smoothstep(.3, 0, r);
    else if (k == 4) { float b = abs(frac(an / 1.0472 + .5) - .5) * 1.0472; float2 p = r * float2(cos(b), sin(b)); a = smoothstep(.09, .03, p.y) * step(p.x, .95); float2 z = p - float2(.55, 0); a = max(a, smoothstep(.09, .03, abs(z.x - p.y)) * step(p.y, .3)); z = p - float2(.28, 0); a = max(a, smoothstep(.09, .03, abs(z.x - p.y)) * step(p.y, .2)); }
    else if (k == 5) { float2 p = float2(abs(q.x) * .605, (1 - q.y) * .552), e = p - float2(.25, .75), b = p - float2(0, 1), g = p - .5 * max(p.x + p.y, 0); float d = p.x + p.y > 1 ? length(e) - .35355 : sqrt(min(dot(b, b), dot(g, g))) * (p.x > p.y ? 1 : -1); a = smoothstep(0, -s * .4 - .02, d); }
    else if (k == 6) { float w = .5 * (1 - q.x * q.x); a = smoothstep(w, w - s * .4 - .02, abs(q.y)) * (.75 + .25 * smoothstep(0, .06, abs(q.y))); }
    else if (k == 7) a = smoothstep(.8, .8 - s, max(abs(q.x), abs(q.y))); else if (k == 8) a = saturate(1 - abs(q.y)) * saturate(1 - q.x * q.x) * (.4 + .6 * saturate(q.x * .5 + .5));
    else if (k == 9) a = smoothstep(.22 + s * .2, .1, abs(r - .75)); else if (k == 10) { float n = h2(floor(q * 3 + 9)); a = saturate(1 - r); a = a * a * (3 - 2 * a) * .35; }
    else if (k == 11) a = smoothstep(.0, s * .5, .5 - max(abs(q.x) * .866 + q.y * .5, -q.y)); else { a = smoothstep(.27, .2, length((q - float2(-.3, .6)) * float2(.8, 1))); a = max(a, step(abs(q.x + .04), .05) * step(q.y, .6) * step(-.8, q.y)); a = max(a, smoothstep(.09, .04, abs(q.y + .8 - (q.x + .04) * .9)) * step(-.09, q.x) * step(q.x, .5)); }
    a = saturate(a) * i.col.a; return float4(i.col.rgb * a, a * R1.w);
}

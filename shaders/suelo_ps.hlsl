#include "mundo.hlsli"
struct G { float4 pos : SV_Position; float3 p : TEXCOORD0; };
float Raya(float2 p, float w) { float2 f = fwidth(p), g = abs(frac(p - .5) - .5), a = saturate((w + f * .5 - g) / max(f, 1e-4)) * saturate(1.5 - f * 2); return max(a.x, a.y); }
// Suelos: 1 mate, 2 brillante, 3 mojado, 4 rejilla de neón, 5 agua, 6 tablero, 7 solo la sombra. Lo que refleja ya está pintado debajo.
float4 main(G i) : SV_Target {
    int k = (int)Piso.w; float3 v = Ojo.xyz - i.p; float l = length(v); v /= l; float3 n = float3(0, 1, 0), c = Piso.rgb; float fr = pow(1 - saturate(abs(v.y)), 5), rough = .85, see = 0, sh = Sombrea(i.p, saturate(Sol.y)), far = smoothstep(14, 60, l);
    [branch] if (k == 7) { float a = (1 - sh) * .55 * smoothstep(9, 3, l) * Sol.w; return float4(0, 0, 0, saturate(a)); }
    float3 glow = 0; [branch] if (k == 2) { rough = .25; see = lerp(.5, 1, fr) * Mas.y; } else [branch] if (k == 3) { float w = smoothstep(.42, .58, f3(float3(i.p.xz * 1.3, 2))); c *= lerp(1, .45, w) * (.8 + .4 * f3(float3(i.p.xz * 14, 5))); rough = lerp(.9, .12, w); see = lerp(.02, lerp(.5, 1, fr), w) * Mas.y; }
    else [branch] if (k == 4) { float2 q = i.p.xz * 3 + float2(0, Ojo.w * RZ.w * .6); float a = Raya(q, .02); glow = Alto.rgb * a * 3 + Alto.rgb * exp(-10 * min(abs(frac(q.x - .5) - .5), abs(frac(q.y - .5) - .5))) * .25 * (1 + A.x * 2); c *= .1; see = lerp(.3, .9, fr) * Mas.y; rough = .3; }
    else [branch] if (k == 5) { float2 q = i.p.xz * 5; float t = Ojo.w, e = .06; float h0 = f3(float3(q + t * .25, t * .35)), hx = f3(float3(q + t * .25 + float2(e, 0), t * .35)), hz = f3(float3(q + t * .25 + float2(0, e), t * .35)); n = normalize(float3(h0 - hx, e * 5 * (1 + l * .15), h0 - hz)); fr = pow(1 - saturate(dot(n, v)), 5); c *= .35; rough = .06; see = lerp(.4, 1, fr) * Mas.y; }
    else [branch] if (k == 6) { float2 q = i.p.xz * 2, f = max(fwidth(q), 1e-3), s = 2 * (abs(frac((q - f * .5) * .5) - .5) - abs(frac((q + f * .5) * .5) - .5)) / f; c = lerp(c, c * .12, .5 - .5 * clamp(s.x, -1, 1) * clamp(s.y, -1, 1)); rough = .3; see = lerp(.12, .9, fr) * Mas.y; }
    float3 h = normalize(v + Sol.xyz), o = c * (SolC.rgb * Sol.w * 1.5 * saturate(Sol.y) * sh + Cielo(n, 1) * SolC.w * .85 * lerp(.75, 1, sh)) + SolC.rgb * Sol.w * sh * pow(saturate(dot(n, h)), 2 / pow(max(rough, .05), 3)) * (1 - rough) * .9 + glow; o = Niebla(o, i.p);
    float a = (1 - saturate(see)) * (1 - far); return float4(ruido(Ver(o), i.pos.xy) * a, a);
}

#include "capa.hlsli"
// Efectos sobre toda la pantalla: 0 viñeta, 1 niebla, 2 rayos de luz, 3 grano, 4 pantalla antigua, 5 destellos, 6 franjas de cine, 7 velo de color.
float Ruido(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(lerp(h2(i), h2(i + float2(1, 0)), f.x), lerp(h2(i + float2(0, 1)), h2(i + 1), f.x), f.y); }
float4 main(P i) : SV_Target {
    float2 q = Lienzo(i.uv), e = (q - .5) * float2(1.777778, 1); float t = T.x * Q.z, F = Q.y * (1 + .8 * Tin2.w * A.x), a = 0, luz = 0; float3 c = Tin.rgb;
    [branch] if (Q.x < .5) a = F * smoothstep(.45, 1.15, length(e * float2(.95, 1.25)));
    else if (Q.x < 1.5) { float2 p = e * 2.2 + float2(t * .09, 0); float n = Ruido(p) * .5 + Ruido(p * 2.1 + t * .05) * .28 + Ruido(p * 4.3 - t * .07) * .15 + Ruido(p * 8.7) * .07; a = F * smoothstep(.28, .85, n) * (.35 + .65 * smoothstep(-.5, .5, e.y)); }
    else if (Q.x < 2.5) { float2 v = (q - R0.xy) * float2(1.777778, 1); float w = atan2(v.y, v.x), n = Ruido(float2(w * 7 + t * .10, t * .13)) * .6 + Ruido(float2(w * 17 - t * .16, 4 + t * .09)) * .4; a = F * .75 * smoothstep(.35, .9, n) * exp(-length(v) * 1.1); luz = 1; }
    else if (Q.x < 3.5) { float n = h2(floor(i.pos.xy) + floor(T.x * 24) * 7.31 % 97) - .5; c = n > 0; a = abs(n) * F * .32; }
    else if (Q.x < 4.5) { c = 0; a = F * (.30 * (.5 + .5 * sin(i.pos.y * 6.28318 / max(3, T.w / 270))) + .12 * smoothstep(.9, 1, sin(q.y * 3 - t * .8))); }
    else if (Q.x < 5.5) { [loop] for (int k = 0; k < 14; k++) { float x = h1(k + .5), y = h1(k * 3.1 + 2), z = h1(k * 5.7 + 9); float2 o = float2(frac(x + t * .006 * (z - .5)), frac(y - t * .008 * (.4 + z))) * 1.3 - .15; float r = .035 + .085 * z, d = length((q - o) * float2(1.777778, 1)) / r; a += smoothstep(1, .82, d) * (.35 + .65 * d * d) * (.25 + .75 * (.5 + .5 * sin(t * (.3 + x) + y * 6))) * .16; } a *= F; luz = 1; }
    else if (Q.x < 6.5) { c = 0; a = abs(e.y) > .5 - F * .16; }
    else a = F;
    a = saturate(a) * Tin.a; return float4(c * a, a * (1 - luz) * R1.w);
}

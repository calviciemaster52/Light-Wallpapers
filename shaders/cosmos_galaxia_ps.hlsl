#include "comun.hlsli"
// Galaxia: se pinta UNA vez al arrancar y se guarda en la gráfica. Cada imagen solo tiene que leerla.
float ns(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(h2(i), h2(i + float2(1, 0)), f.x), lerp(h2(i + float2(0, 1)), h2(i + 1), f.x), f.y); }
float fbm(float2 p) { float s = 0, a = .5; for (int k = 0; k < 6; k++) { s += a * ns(p); p = float2(p.x * 1.6 - p.y * 1.2, p.x * 1.2 + p.y * 1.6) + 7.3; a *= .5; } return s; }
float4 main(P i) : SV_Target {
    float2 p = (i.uv - .5) * float2(T.y, 1);
    float a = p.x * .87 - p.y * .49, d = p.x * .49 + p.y * .87;      // a lo largo y a lo ancho de la banda
    float2 w = float2(fbm(p * 2.1 + 3.7), fbm(p * 2.1 + 19.1)) - .49;
    d += w.x * .20; a += w.y * .25;
    float body = exp(-pow(d / (.135 + .05 * exp(-a * a * 3)), 2)), halo = exp(-pow(d / .40, 2)), core = exp(-a * a * 3.2);
    float gas = fbm(float2(a * 3.2, d * 6.5) + w * 1.6 + 11), fine = fbm(float2(a * 9, d * 16) + w * 4);
    float dust = smoothstep(.44, .66, fbm(float2(a * 4.2, d * 11) + w * 3 + 31)) * exp(-pow((d + .012) / .085, 2));
    float3 c = float3(.006, .008, .022) + float3(.030, .034, .115) * halo * (.35 + gas);
    c += lerp(float3(.17, .10, .46), float3(.62, .33, .66), saturate(gas * 1.5 - .28 + core * .22)) * body * pow(saturate(gas * 1.35), 1.7) * (.55 + .85 * core) * (.55 + .9 * fine);
    c += float3(.95, .72, .82) * pow(body, 5) * core * pow(saturate(fine * 1.45), 3) * .85;
    c += float3(.03, .12, .30) * smoothstep(.45, .85, fbm(p * 1.7 + 41)) * halo * .55;
    c *= 1 - .74 * dust;
    float s = h2(i.pos.xy), m = h2(i.pos.yx + 17.3);      // polvo de estrellas, más denso en la banda
    c += lerp(float3(.75, .80, 1), float3(1, .86, .80), m) * step(1 - .0018 - .018 * body, s) * (.10 + .50 * m * m * m) * (1 - .6 * dust);
    return float4(min(c, 1), 1);
}

#include "solido.hlsli"
// Figuras con volumen. Cada copia de una repetición se coloca aquí, así que mil cuestan casi como una.
cbuffer Aristas : register(b5) { float4 Ar[192]; };
#ifdef HUESOS
cbuffer Huesos : register(b6) { float4 Hu[750]; };      // tres filas por hueso
struct E { float3 p : POSITION; float4 n : NORMAL; float2 uv : TEXCOORD0; float4 c : COLOR0; uint4 j : BLENDINDICES; float4 w : BLENDWEIGHT; };
#else
struct E { float3 p : POSITION; float4 n : NORMAL; float2 uv : TEXCOORD0; float4 c : COLOR0; };
#endif
float3 Ry(float3 p, float a) { float s, c; sincos(a, s, c); return float3(p.x * c + p.z * s, p.y, p.z * c - p.x * s); }
F main(E e, uint id : SV_InstanceID) {
#ifdef HUESOS
    { float4 a = 0, b = 0, c = 0, q = float4(e.p, 1); [unroll] for (int k = 0; k < 4; k++) { uint h = e.j[k] * 3; a += Hu[h] * e.w[k]; b += Hu[h + 1] * e.w[k]; c += Hu[h + 2] * e.w[k]; } e.p = float3(dot(a, q), dot(b, q), dot(c, q)); e.n.xyz = normalize(float3(dot(a.xyz, e.n.xyz), dot(b.xyz, e.n.xyz), dot(c.xyz, e.n.xyz)) + 1e-7); }
#endif
    F f; float3 p = e.p, n = e.n.xyz; uint copy = Rep.x < 0 ? (uint)Rep.y - 1 - id : id, edges = (uint)Piel.w;      // al revés cuando así salen antes las de delante
    f.o = p; if (edges > 0) { uint k = id % edges; copy = id / edges; float4 a = Ar[k * 2], b = Ar[k * 2 + 1]; float3 y = normalize(b.xyz - a.xyz + float3(0, 1e-5, 0)), x = normalize(cross(y, abs(y.y) > .9 ? float3(1, 0, 0) : float3(0, 1, 0))), z = cross(x, y); bool top = p.y > 0; float w = top ? b.w : a.w; p = (top ? b.xyz : a.xyz) + (x * p.x + y * p.y + z * p.z) * 2 * w; n = x * n.x + y * n.y + z * n.z; f.o = p; }
    float i = copy, N = Rep.y, g = Rep.z * 1.15, band = Banda(frac(i * .6180339) * 46 * (N > 1 ? 1 : 0)); int k = (int)abs(Rep.x); float3 at = 0; float turn = Vivo.x, r1 = h1(i * 1.37 + .5), r2 = h1(i * 2.71 + 3.1), r3 = h1(i * 5.13 + 7.7), size = 1;
    if (N > 1) {
        float side = ceil(sqrt(N)); float2 cell = float2(i % side, floor(i / side)) - (side - 1) * .5;
        if (k == 1) { at.x = (i - (N - 1) * .5) * g; band = Banda(i / N * 46); } else if (k == 2) { at.xz = cell * g; band = Banda(length(cell) / max(side * .7, 1) * 46); } else if (k == 3) { at.xy = cell * g * float2(1, -1); band = Banda(abs(cell.x) / max(side * .5, 1) * 46); }
        else if (k == 4) { float a = i / N * 6.283185; at = float3(sin(a), 0, cos(a)) * max(g * N / 6.283185, g * .5); turn += a; band = Banda(abs(i / N * 2 - 1) * 46); } else if (k == 5) { float a = i * .55; at = float3(sin(a) * g * 1.6, (i - (N - 1) * .5) * g * .13, cos(a) * g * 1.6); turn += a; }
        else if (k == 6) { float y = 1 - (i + .5) / N * 2, a = i * 2.3999632, q = sqrt(1 - y * y); at = float3(sin(a) * q, y, cos(a) * q) * g * sqrt(N) / 3.3; turn += a; } else if (k == 7) at = (float3(r1, r2, r3) - .5) * g * pow(N, 1 / 3.) * 1.25;
        else if (k == 8) { float a = i * 2.3999632, L = g * N * .16; at = float3(sin(a) * g * 1.9, cos(a) * g * 1.9, frac(i / N + Ojo.w * .05) * L - L * .75); turn += a; } else if (k == 9) { float q = ceil(pow(N, 1 / 3.) - .001); at = (float3(i % q, floor(i / q) % q, floor(i / (q * q))) - (q - 1) * .5) * g; }
        else if (k == 10) { at.xz = cell * g; at.y = (sin(cell.x * .55 + Ojo.w * 1.5) + sin(cell.y * .45 + Ojo.w * 1.1)) * g * .45; }
        size *= 1 - Rep.w * .65 * r1; turn += Rep.w * r2 * 6.283185; at.y += Rep.w * (k == 2 ? 0 : (r3 - .5) * g * .5);
    } else band = A.x;
    float3 sc = size; float up = Vivo.z * band; if (edges == 0) { sc.y *= 1 + up * 3; p.y += N > 1 && (k == 1 || k == 2 || k == 10) ? .5 : 0; } else sc *= 1 + up; p = Ry(p * sc, turn); if (edges == 0 && N > 1 && (k == 1 || k == 2 || k == 10)) p.y -= .5; n = Ry(n / sc, turn); p = Ry(p + at, Vivo.y); n = Ry(n, Vivo.y);
    float4 q = float4(p, 1); float3 w = float3(dot(W0, q), dot(W1, q), dot(W2, q)); n = normalize(float3(dot(W0.xyz, n), dot(W1.xyz, n), dot(W2.xyz, n)) + 1e-7); f.k = float2(up, w.y - Mas.x);
    { uint q = (uint)round(max(e.n.w, 0) * 127); f.m = q > 0 ? float2(q > 63 ? 1 : 0, ((q - 1) % 63) / 62.0) : float2(-1, 0); } f.p = w; f.n = n;      // la luz se calcula siempre sobre la figura de verdad; lo que baja al otro lado del suelo es solo el dibujo
#ifndef SOMBRA
    if (Vivo.w > .5) { w.y = 2 * Mas.x - w.y; if (Piso.w == 5) w.x += sin(w.y * 42 + Ojo.w * 2.3 + w.z * 7) * .010 * saturate((Mas.x - w.y) * 5); }
#endif
    f.uv = e.uv; float3 own = e.c.bgr, tone = lerp(Tinte.rgb, Otro.rgb, e.c.a); tone = lerp(tone, lerp(Tinte.rgb, Otro.rgb, r2), N > 1 ? Rep.w * .8 : 0) * (1 + (r3 - .5) * Rep.w * .5); f.c = float4(tone * Lin(own), Tinte.a); q = float4(w, 1);
#ifdef SOMBRA
    f.pos = float4(dot(S0, q) * 2 - 1, 1 - dot(S1, q) * 2, dot(S2, q), 1);
#else
    f.pos = float4(dot(V0, q), dot(V1, q), dot(V2, q), dot(V3, q));
#endif
    return f;
}

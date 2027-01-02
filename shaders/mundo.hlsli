#include "comun.hlsli"
// Mundo 3D. Medidas: 1 es el alto de la pantalla; la pantalla queda en z = 0 y el que mira, en z positiva. Las cuentas de luz van en lineal.
cbuffer Mundo : register(b3) {
    float4 V0, V1, V2, V3;      // del mundo a la pantalla
    float4 S0, S1, S2;          // del mundo al mapa de sombras: u, v y profundidad
    float4 Ojo;     // desde dónde se mira; w: tiempo
    float4 Sol;     // hacia dónde está el sol; w: fuerza
    float4 SolC;    // su color; w: luz de ambiente
    float4 Alto;    // color de arriba; w: tipo de cielo
    float4 Bajo;    // color del horizonte; w: niebla
    float4 Piso;    // color del suelo; w: tipo
    float4 Mas;     // x: altura del suelo; y: cuánto refleja; z: tamaño de un punto de sombra; w: 1 si hay sombras
    float4 RX, RY, RZ;      // del punto de la pantalla a la dirección en que se mira; RZ.w: velocidad del cielo
};
Texture2D<float4> Foto : register(t0); Texture2D<float> Sombra : register(t4); Texture2D<float4> Giro : register(t5);      // Giro: la foto que envuelve el mundo
SamplerState S : register(s0); SamplerComparisonState SC : register(s1); SamplerState SR : register(s2);
float n3(float3 p) { float3 i = floor(p), f = p - i; f = f * f * (3 - 2 * f); float2 a = i.xy + i.z * float2(37, 17), b = a + float2(37, 17); return lerp(lerp(lerp(h2(a), h2(a + float2(1, 0)), f.x), lerp(h2(a + float2(0, 1)), h2(a + 1), f.x), f.y), lerp(lerp(h2(b), h2(b + float2(1, 0)), f.x), lerp(h2(b + float2(0, 1)), h2(b + 1), f.x), f.y), f.z); }
float f3(float3 p) { float v = 0, w = .5; [unroll] for (int i = 0; i < 4; i++) { v += n3(p) * w; p = p * 2.03 + 11.7; w *= .5; } return v / .9375; }
float3 Lin(float3 c) { return c * c * (c * .305306 + .682171) + c * .0125228; }
float3 Ver(float3 c) { c = c * (2.51 * c + .03) / (c * (2.43 * c + .59) + .14); return pow(saturate(c), 1 / 2.2); }      // de luz a pantalla, sin quemar los brillos
// El cielo en una dirección. rough: 0 con todo detalle, 1 solo su luz media, -1 tal como se ve de fondo.
float3 Cielo(float3 d, float rough) {
    int k = (int)Alto.w; bool seen = rough < 0; rough = max(rough, 0); float y = d.y, s = saturate(dot(d, Sol.xyz)), blur = .08 + rough; float3 c = 0;
    [branch] if (k == 7) { float2 uv = float2(atan2(d.x, abs(d.z) < 1e-5 ? 1e-5 : -d.z) * .1591549 + .5, acos(clamp(d.y, -1, 1)) * .3183099); return Lin(Giro.SampleLevel(SR, uv, rough * 7).rgb); }
    [branch] if (k == 0 || k == 5) {      // estudio: fondo limpio y tres paneles de luz
        c = lerp(Bajo.rgb, Alto.rgb, smoothstep(-.35, .75 + rough, y)); if (seen) return c * .8; float w = .03 + rough * .6; float3 p = d / max(abs(d.y), .2);
        float up = smoothstep(.55 - w, .55 + w, y) * smoothstep(.75 + w, .75 - w, abs(d.x)) * 2.2, side = smoothstep(.72 - w, .72 + w, -d.x) * smoothstep(.45 + w, .45 - w, abs(y - .1)) * 1.6, back = smoothstep(.80 - w, .80 + w, d.x) * smoothstep(.55 + w, .55 - w, abs(y)) * .8;
        return c * .8 + (up + side + back) * lerp(1.3, .22, sqrt(rough)) * SolC.rgb * (.3 + .4 * Sol.w);
    }
    [branch] if (k == 6) { float a = smoothstep(-.9, .9, d.x); c = lerp(Alto.rgb, Bajo.rgb, a); float g = exp(-abs(y) * 7 / (1 + rough * 3)); float3 r = c * (.10 + .9 * g) + Alto.rgb * pow(saturate(-d.x * .9 + y * .3), 6 / blur * .2) * 2.5 + Bajo.rgb * pow(saturate(d.x * .9 + y * .3), 6 / blur * .2) * 2.5; return r; }      // neón
    c = lerp(Bajo.rgb, Alto.rgb, pow(saturate(y * 1.15 + .03), k == 3 ? .7 : .55)); if (y < 0) c = lerp(c, Bajo.rgb * .55, smoothstep(0, -.5 - rough, y));
    [branch] if (k == 1) return c;
    float3 sun = SolC.rgb * Sol.w; c += sun * (pow(s, 6) * (k == 3 ? .55 : .10) + pow(s, 64 / (1 + rough * 40)) * (k == 4 ? .10 : .45) / (1 + rough * 2)); if (rough < .35) c += sun * smoothstep(.99955 - rough * .05, .9998, s) * (k == 4 ? 3 : 14) * (1 - rough * 2.5);
    [branch] if (k == 4 && rough < .3 && y > 0) { float3 q = d * 170, g = floor(q); float r = h1(dot(g, float3(1, 57, 113))); float3 o = q - g - .5; float z = smoothstep(.975, 1, r) * smoothstep(.32, 0, length(o)) * (.6 + .4 * sin(Ojo.w * 2 + r * 900)); c += z * saturate(y * 4) * lerp(float3(1, .8, .6), float3(.7, .85, 1), frac(r * 77)) * 2.2 * (1 - rough * 3); float m = f3(d * 3 + float3(0, 2, 0)); c += Alto.rgb * 2 * pow(m, 3) * saturate(y * 2); }
    [branch] if ((k == 2 || k == 3) && y > .015 && rough < .5) { float2 p = d.xz / (y + .12) * .9 + Ojo.w * RZ.w * .02; float a = f3(float3(p, Ojo.w * RZ.w * .01)), m = smoothstep(.50, .74, a) * smoothstep(.015, .22, y); [branch] if (m > 0) { float b = f3(float3(p * 1.15 + Sol.xz * .12, 1.3)); float3 w = lerp(Bajo.rgb * .75, SolC.rgb * (.55 + .45 * Sol.w), saturate(.55 + (a - b) * 2.4)) + sun * pow(s, 8) * .5; c = lerp(c, w, m * (1 - rough)); } }
    return c;
}
// Lo que rodea a una figura: el cielo y, hacia abajo, el suelo con su luz
float3 Entorno(float3 d, float rough) {
    float w = .04 + rough * .7, a = Piso.w > 0 && Piso.w < 7 ? smoothstep(w, -w, d.y) : 0; bool deja = Piso.w == 2 || Piso.w == 5; float3 c = 0; [branch] if (a < 1 || deja) c = Cielo(a > 0 ? float3(d.x, abs(d.y) + .001, d.z) : d, rough); [branch] if (a <= 0) return c;      // mirando al suelo, el cielo no hace falta
   
    float3 g = Piso.rgb * (SolC.rgb * Sol.w * .8 * saturate(Sol.y) + Cielo(float3(0, 1, 0), 1) * SolC.w * .6); if (deja) g = lerp(g, c, .45 * Mas.y); if (Piso.w == 4) g = g * .2 + Alto.rgb * .12; return lerp(c, g, a);
}
float Sombrea(float3 p, float nl) {      // cuánto sol llega a un punto
    [branch] if (Mas.w < .5) return 1; float4 q = float4(p, 1); float3 u = float3(dot(S0, q), dot(S1, q), dot(S2, q)); if (any(abs(u.xy - .5) > .495) || u.z > 1) return 1; float z = u.z - .0012 - .0035 * (1 - nl), v = 0;
    [unroll] for (int a = -1; a < 2; a++) [unroll] for (int b = -1; b < 2; b++) v += Sombra.SampleCmpLevelZero(SC, u.xy + float2(a, b) * Mas.z * 1.4, z); return v / 9;
}
float3 Niebla(float3 c, float3 p) { float3 d = p - Ojo.xyz; float l = length(d); float a = 1 - exp(-l * Bajo.w * Bajo.w * .9); [branch] if (Alto.w < .5 || a <= .002) return c; d.y = max(d.y, 0); return lerp(c, Cielo(normalize(d + float3(0, .001, 0)), 1), a); }
float3 Brdf(float3 n, float3 v, float3 alb, float metal, float rough, float3 p, float occ) {
    float3 l = Sol.xyz, h = normalize(l + v), f0 = lerp(.04, alb, metal); float nv = max(dot(n, v), 1e-3), nl = saturate(dot(n, l)), nh = saturate(dot(n, h)), vh = saturate(dot(v, h)), a = max(rough * rough, .003), a2 = a * a, d = nh * nh * (a2 - 1) + 1;
    float ggx = a2 / (3.14159 * d * d), k = (rough + 1) * (rough + 1) / 8, g = 1 / ((nv * (1 - k) + k) * (nl * (1 - k) + k) * 4); float3 f = f0 + (1 - f0) * pow(1 - vh, 5), sun = SolC.rgb * Sol.w * 2.6 * nl * Sombrea(p, nl);
    float3 dif = alb * (1 - metal), c = (dif * (1 - f) / 3.14159 * 1.6 + min(ggx, 400) * g * f) * sun; float4 r = rough * float4(-1, -.0275, -.572, .022) + float4(1, .0425, 1.04, -.04); float b = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y; float2 e = float2(-1.04, 1.04) * b + r.zw;
    float3 rd = reflect(-v, n); return c + (dif * Entorno(n, 1) * SolC.w * .85 + Entorno(rd, rough) * (f0 * e.x + e.y) * (.35 + .65 * SolC.w)) * occ;
}

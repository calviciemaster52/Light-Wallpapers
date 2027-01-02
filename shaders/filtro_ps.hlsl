// Generado por recursos/efectos.py: no se edita a mano. Un programa por efecto (NUM), para que cada uno cueste solo lo suyo.
cbuffer Filtro : register(b2) {
    float4 P;       // mandos 0 a 3
    float4 P2;      // x: mando 4; y: tiempo; z: pasada
    float4 K;       // color
    float4 S;       // medida de la imagen y su inversa
    float4 X;       // centro y media medida de la capa, de 0 a 1
    float4 Y;       // música: graves, medios, agudos, conjunto
    float4 Z;       // ratón: posición de 0 a 1 y presencia; w: puntos por punto de diseño (alto entre 1080)
};
Texture2D<float4> I0 : register(t0); Texture2D<float4> I1 : register(t1); SamplerState S0 : register(s0);
struct A { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
float h1(float n) { return frac(sin(n) * 43758.5453); } float h2(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float Noise(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(lerp(h2(i), h2(i + float2(1, 0)), f.x), lerp(h2(i + float2(0, 1)), h2(i + 1), f.x), f.y); }
float Fbm(float2 p) { return Noise(p) * .55 + Noise(p * 2.03 + 3.1) * .28 + Noise(p * 4.1 + 7.7) * .17; }
float4 L(float2 uv) { return I0.SampleLevel(S0, uv, 0); }
float4 Lz(float2 uv) { float2 v = abs((uv - X.xy) / X.zw); return max(v.x, v.y) > 1.0005 ? 0 : L(uv); }
float Lum(float3 c) { return dot(c, float3(.2126, .7152, .0722)); }
float3 U(float4 c) { return c.rgb / max(c.a, 1e-4); } float4 Pm(float3 c, float a) { return float4(max(c, 0) * a, a); }
float2 Dir(float d) { d *= .0174533; return float2(cos(d), sin(d)); }
float2 Rot(float2 v, float a) { float s, c; sincos(a, s, c); return float2(v.x * c - v.y * s, v.x * s + v.y * c); }
float2 C(float2 p) { return X.xy + (p * 2 - 1) * X.zw; }
float3 Hue(float3 c, float a) { float3 k = .57735; float s, co; sincos(a, s, co); return c * co + cross(k, c) * s + k * dot(k, c) * (1 - co); }
float4 GaussDir(float2 uv, float2 r) { float4 c = 0; float w = 0; [loop] for (int i = -12; i <= 12; i++) { float g = exp(-i * i / 52.0); c += L(uv + r * i / 12.0 * S.zw) * g; w += g; } return c / w; }
float4 Gauss(float2 uv, float r) { return GaussDir(uv, P2.z < .5 ? float2(r, 0) : float2(0, r)); }
float Edge(float2 uv, float w) { float2 d = w * S.zw; float4 k = float4(Lum(L(uv - float2(d.x, 0)).rgb), Lum(L(uv + float2(d.x, 0)).rgb), Lum(L(uv - float2(0, d.y)).rgb), Lum(L(uv + float2(0, d.y)).rgb)); float2 a = float2(L(uv - float2(d.x, 0)).a - L(uv + float2(d.x, 0)).a, L(uv - float2(0, d.y)).a - L(uv + float2(0, d.y)).a); return length(float2(k.x - k.y, k.z - k.w)) * 1.4 + length(a) * .6; }
float4 main(A en) : SV_Target {
    float2 uv = en.uv; float asp = S.x / S.y, px = Z.w, t = P2.y;
#if NUM == 0      // Desenfocar
    return Gauss(uv, P.x * P.x * 90 * px);
#elif NUM == 1      // Barrido
    float2 d = Dir(P.y) * P.x * 160 * px * S.zw; float4 c = 0; [loop] for (int i = -14; i <= 14; i++) c += L(uv + d * i / 14.0); return c / 29;
#elif NUM == 2      // Zoom explosivo
    float2 o = C(P.yz); float4 c = 0; float n = h2(uv * S.xy) ; [loop] for (int i = 0; i < 28; i++) c += L(o + (uv - o) * (1 - P.x * .45 * (i + n) / 28.0)); return c / 28;
#elif NUM == 3      // Desenfoque giratorio
    float2 o = C(P.yz), v = (uv - o) * float2(asp, 1); float n = h2(uv * S.xy); float4 c = 0; [loop] for (int i = 0; i < 28; i++) c += L(o + Rot(v, (i + n - 14) / 28.0 * P.x * .9) / float2(asp, 1)); return c / 28;
#elif NUM == 4      // Enfocar
    float2 d = S.zw * P.y * px; float4 c = L(uv), m = (L(uv + float2(d.x, 0)) + L(uv - float2(d.x, 0)) + L(uv + float2(0, d.y)) + L(uv - float2(0, d.y))) / 4; return float4(clamp(c.rgb + (c.rgb - m.rgb) * P.x, 0, c.a), c.a);
#elif NUM == 5      // Maqueta (foco en una franja)
    float k = smoothstep(P.z * .5, P.z * .5 + .3, abs(uv.y - P.y)); return Gauss(uv, P.x * P.x * 80 * px * k);
#elif NUM == 6      // Cristal esmerilado
    float4 c = 0; [loop] for (int i = 0; i < 16; i++) { float a = h2(uv * S.xy + i * 7.3) * 6.283, r = sqrt(h2(uv * S.yx + i * 3.1)); c += L(uv + float2(cos(a), sin(a)) * r * P.x * 34 * px * S.zw); } c /= 16; c.rgb += (h2(uv * S.xy) - .5) * P.y * .15 * c.a; return c;
#elif NUM == 7      // Resplandor
    float r = P.y * P.y * 110 * px; if (P2.z < .5) { float4 c = 0; float w = 0; [loop] for (int i = -14; i <= 14; i++) { float g = exp(-i * i / 70.0); float4 q = L(uv + float2(i * r / 14 * S.z, 0)); q.rgb *= smoothstep(P.z - .1, P.z + .25, Lum(q.rgb)); c += q * g; w += g; } return c / w; } if (P2.z < 1.5) return GaussDir(uv, float2(0, r)); float4 b = I1.SampleLevel(S0, uv, 0); float3 g2 = L(uv).rgb * K.rgb * P.x * .75; return float4(b.rgb + g2, saturate(b.a + Lum(g2) * .25 * (1 - b.a)));
#elif NUM == 8      // Sombra
    if (P2.z < 1.5) return Gauss(uv, P.z * P.z * 80 * px); float4 b = I1.SampleLevel(S0, uv, 0); float s = L(uv - Dir(P.y) * P.x * 90 * px * S.zw).a * P.w; return float4(b.rgb + K.rgb * s * (1 - b.a), b.a + s * (1 - b.a));
#elif NUM == 9      // Contorno
    float4 b = L(uv); [branch] if (b.a >= 1) return b; float w = (.6 + P.x * 24) * px, m = 0; [loop] for (int i = 0; i < 32; i++) { float2 d = float2(cos(i * .19635), sin(i * .19635)); m = max(m, max(L(uv + d * w * S.zw).a, L(uv + d * w * .5 * S.zw).a)); } m = lerp(m, smoothstep(0, 1, m) * .7, P.y); return float4(b.rgb + K.rgb * m * (1 - b.a), b.a + m * (1 - b.a));
#elif NUM == 10      // Neón
    float4 b = L(uv); float e = 0; [loop] for (int i = 1; i <= 4; i++) e += Edge(uv, (.6 + P.y * 9) * px * i * .6) / i; float3 g = K.rgb * e * P.x * .7 + pow(saturate(e * .6), 3) * P.x * .35; return float4(b.rgb * P.z + g, saturate(b.a * P.z + Lum(g)));
#elif NUM == 11      // Rayos desde la luz
    float2 o = C(float2(P.w, P2.x)); float n = h2(uv * S.xy); float3 g = 0; [loop] for (int i = 0; i < 36; i++) { float k = (i + n) / 36.0; float4 c = L(uv + (o - uv) * k * P.x); g += c.rgb * smoothstep(P.z - .1, P.z + .2, Lum(c.rgb)) * (1 - k); } float4 b = L(uv); g *= K.rgb * P.y / 12; return float4(b.rgb + g, saturate(b.a + Lum(g) * .3 * (1 - b.a)));
#elif NUM == 12      // Brillo que recorre
    float4 b = L(uv); float2 d = Dir(P.w); float k = dot((uv - X.xy) / X.zw, d), at = frac(t * P.z * .22) * 4 - 2; b.rgb += K.rgb * b.a * P.x * exp(-(k - at) * (k - at) / ((.03 + P.y * .5) * (.03 + P.y * .5))); return b;
#elif NUM == 13      // Relieve
    float4 b = L(uv); float2 d = Dir(P.z) * (1 + P.y * 12) * px * S.zw; float4 m = L(uv - d), n = L(uv + d); float e = (m.a + Lum(m.rgb) * .6) - (n.a + Lum(n.rgb) * .6); b.rgb += b.a * (e > 0 ? K.rgb * e * P.x * .6 : e * P.x * .45); b.rgb = clamp(b.rgb, 0, b.a); return b;
#elif NUM == 14      // Destello de cine
    float3 g = 0; float n = h2(uv * S.xy); [loop] for (int i = -22; i <= 22; i++) { float k = (i + n) / 22.0; float4 c = L(uv + float2(k * P.x * .5, 0)); g += c.rgb * smoothstep(P.z - .1, P.z + .15, Lum(c.rgb)) * pow(1 - abs(k * .97), 2.0); } float4 b = L(uv); g *= K.rgb * P.y / 7; return float4(b.rgb + g, saturate(b.a + Lum(g) * .3 * (1 - b.a)));
#elif NUM == 15      // Luz que late
    float4 b = L(uv); float k = (.5 + .5 * sin(t * P.y * 2)) * P.x * (1 - P.z) + Y.x * P.z * P.x * 2; b.rgb = min(b.rgb * (1 + k), b.a * (1 + k)); return b;
#elif NUM == 16      // Linterna del ratón
    float4 b = L(uv); float d = length((uv - Z.xy) * float2(asp, 1)); float k = exp(-d * d / (P.x * P.x) * 3) * Z.z; b.rgb *= lerp(1 - P.y, 1, k) + K.rgb * k * P.z; b.rgb = min(b.rgb, b.a * 1.5); return b;
#elif NUM == 17      // Destellos de profundidad
    float4 b = L(uv); float2 d = float2(24, 11) * px * S.zw; float z = saturate(uv.y * .7 + Lum(b.rgb + L(uv + d).rgb + L(uv - d).rgb) * .2), g = 0; [loop] for (int k = 0; k < 3; k++) { float q = (k + .5) / 3, w = saturate(1.25 - abs(z - q) * 4); [branch] if (w > 0) { float2 p = (uv - (Z.xy - .5) * Z.z * P2.x * q * .07) * float2(asp, 1) * (40 - k * 15) * (1.5 - P.z * 1.1) + k * 17.3 + float2(sin(t * .13 + k), -t * .06 * P.w), i = floor(p); float h = h2(i), e = frac(h * 57.3); [branch] if (h < P.y * .8) { float2 f = abs(p - i - .5 - (float2(e, frac(h * 391.7)) - .5) * .4); float r = dot(f, f); g += w * pow(saturate(sin(t * P.w * (.5 + e) + h * 90)), 4) * pow(saturate(1 - r * 10), 2) * (.005 / (r + .004) + .003 / (f.x * f.y * 9 + .0016)); } } } float s = h2(floor(uv * S.xy / (2 * px))); g += step(.965, s) * pow(.5 + .5 * sin(z * 16 - t * P.w * 1.3), 10) * (.3 + .7 * sin(t * P.w * 3 + s * 900)) * P.y * .9; b.rgb = min(b.rgb + K.rgb * b.a * max(g, 0) * P.x, b.a); return b;
#elif NUM == 18      // Cáusticas (luz bajo el agua)
    float4 b = L(uv); float2 q = uv * float2(asp, 1) * (22 - P.y * 17); float k = t * P.z * .6; q += .7 * sin(q.yx * 1.1 + float2(k, 1.7 - k * .8)); q += .42 * sin(q.yx * 1.9 + float2(2.1 - k * 1.1, k * .9)); float2 r = Rot(q, .9) * .62 + 1.4 * sin(q.yx * .5 - k * .5); float w = .2 - P.w * .17; float3 e = float3(-.03, 0, .03), g = w / (abs(cos(q.x) + cos(q.y) + e) + w), h = w / (abs(cos(r.x) + cos(r.y) + e) + w); g = (g * g * (.35 + h) + h * h * .4) * lerp(1, saturate(1.15 - uv.y), P2.x); b.rgb = min(b.rgb + (b.rgb * 1.2 + b.a * .12) * K.rgb * g * P.x, b.a); return b;
#elif NUM == 19      // Sombras de nubes
    float4 b = L(uv); float y = uv.y - P2.x, k = t * P.z * .25, n = 0, a = .5; float2 q = lerp(uv * float2(asp, 1), float2((uv.x - .5) * asp, -.6) / (max(y, 0) + .3) * .7, saturate(P2.x * 8)) * (9 - P.y * 7) - Dir(P.w) * k; [unroll] for (int i = 0; i < 4; i++) { n += a * sin(q.x + 1.2 * sin(q.y * .9 + k * .3 * i + i)); q = float2(q.x * 1.2 - q.y * 1.7, q.x * 1.7 + q.y * 1.2) + 2.3; a *= .55; } b.rgb = min(b.rgb * lerp(1, lerp(1.25, K.rgb, smoothstep(-.28, .34, n)), P.x * (P2.x > 0 ? smoothstep(-.02, .22, y) : 1)), b.a); return b;
#elif NUM == 20      // Brillo de ojos y luces
    if (P2.z < 1.5) { float2 d = (P2.z < .5 ? float2(1, 0) : float2(0, 1)) * (4 + P.z * 60) * px * S.zw / 3; float3 s = 0; [unroll] for (int i = -3; i <= 3; i++) { float3 c = L(uv + d * i).rgb; if (P2.z < .5) { float v = max(c.r, max(c.g, c.b)); c *= smoothstep(P.w, P.w + .25, (v - min(c.r, min(c.g, c.b))) * (.4 + v * .6)); } s += c * exp(-i * i / 4.0) / 3.43; } return float4(s, 1); } float4 b = I1.SampleLevel(S0, uv, 0); float m = max(b.r, max(b.g, b.b)), k = lerp(.5 + .5 * sin(t * P.y * 1.6 + uv.x * 3 + sin(uv.y * 4)), Y.w * 1.5, P2.x); m = smoothstep(P.w, P.w + .25, (m - min(b.r, min(b.g, b.b))) * (.4 + m * .6)); b.rgb = min(b.rgb + (b.rgb * m * .7 + L(uv).rgb * (.4 + P.z) * b.a) * k * P.x, b.a); return b;
#elif NUM == 21      // Brillo, contraste y color
    float4 c = L(uv); float3 r = U(c) * exp2(P.w); r = pow(max(r, 0), 1 / max(P2.x, .1)); r = (r - .5) * (1 + P.y * (P.y > 0 ? 1.5 : 1)) + .5 + P.x * .5; r = lerp(Lum(r).xxx, r, P.z); return Pm(r, c.a);
#elif NUM == 22      // Cambiar el tono
    float4 c = L(uv); return Pm(Hue(U(c), P.x * .0174533 + t * P.y), c.a);
#elif NUM == 23      // Temperatura
    float4 c = L(uv); float3 r = U(c), m = float3(1 + P.x * .28, 1 - P.y * .22, 1 - P.x * .30); float l = Lum(r); r *= m; r *= l / max(Lum(r), 1e-3) * .6 + .4; return Pm(r, c.a);
#elif NUM == 24      // Teñir
    float4 c = L(uv); float3 r = U(c); return Pm(lerp(r, Lum(r) * K.rgb * 1.5, P.x), c.a);
#elif NUM == 25      // Dos tintas
    float4 c = L(uv); float3 r = U(c), d = Hue(K.rgb, P.y * .0174533) * .22; float l = saturate((Lum(r) - .5) * P.z + .5); return Pm(lerp(r, lerp(d, K.rgb * .35 + .65, smoothstep(0, 1, l)) * lerp(1, K.rgb + .15, 1 - l), P.x), c.a);
#elif NUM == 26      // Blanco y negro
    float4 c = L(uv); float3 r = U(c); return Pm(lerp(r, saturate((Lum(r) - .5) * P.y + .5).xxx, P.x), c.a);
#elif NUM == 27      // Sepia
    float4 c = L(uv); float3 r = U(c); float l = Lum(r); return Pm(lerp(r, float3(l * 1.12 + .06, l * .92 + .03, l * .68), P.x), c.a);
#elif NUM == 28      // Color de cine
    float4 c = L(uv); float3 r = U(c); float l = Lum(r); float3 g = r * lerp(float3(.72, 1.02, 1.22), float3(1.18, 1.0, .78), smoothstep(.15, .75, l)); g = g * g * (3 - 2 * saturate(g)) * .35 + g * .65; return Pm(lerp(r, g, P.x), c.a);
#elif NUM == 29      // Negativo
    float4 c = L(uv); float3 r = U(c); return Pm(lerp(r, 1 - r, P.x), c.a);
#elif NUM == 30      // Pocos colores
    float4 c = L(uv); float n = floor(P.x); return Pm(floor(U(c) * n * .999) / (n - 1), c.a);
#elif NUM == 31      // Umbral
    float4 c = L(uv); float k = smoothstep(P.x - P.y * .5 - .002, P.x + P.y * .5 + .002, Lum(U(c))); return Pm(K.rgb * k, c.a);
#elif NUM == 32      // Arcoíris
    float4 c = L(uv); float k = dot((uv - .5) * float2(asp, 1), Dir(P.w)) * (1 + P.y * 6) - t * P.z * .3; float3 w = .5 + .5 * cos(6.283 * (k + float3(0, .33, .67))), r = U(c); return Pm(lerp(r, r * .35 + w * (Lum(r) * .9 + .1), P.x), c.a);
#elif NUM == 33      // Cámara térmica
    float4 c = L(uv); float l = Lum(U(c)); float3 h = saturate(float3(l * 3 - .9, l * 3 - 1.7, l < .35 ? l * 2.6 : l > .85 ? (l - .85) * 6 : max(0, 1.6 - l * 3))); return Pm(lerp(U(c), h, P.x), c.a);
#elif NUM == 34      // Visión nocturna
    float4 c = L(uv); float l = pow(max(Lum(U(c)), 0), .7) * 1.2 + (h2(uv * S.xy + floor(t * 20) % 91) - .5) * P.y * .4; l *= .92 + .08 * sin(uv.y * S.y * 1.6 / px); return Pm(lerp(U(c), float3(.12, 1, .28) * l, P.x), c.a);
#elif NUM == 35      // Quitar un color (croma)
    float4 c = L(uv); float3 r = U(c); float2 a1 = float2(r.b - Lum(r), r.r - Lum(r)), b1 = float2(K.b - Lum(K.rgb), K.r - Lum(K.rgb)); float d = length(a1 - b1), k = smoothstep(P.x * .6, P.x * .6 + P.y * .5 + .01, d); float3 n = normalize(K.rgb - Lum(K.rgb) + 1e-4); r -= n * max(0, dot(r - Lum(r), n)) * P.z * (1 - k * .5); return Pm(r, c.a * k);
#elif NUM == 36      // Niveles
    float4 c = L(uv); return Pm(pow(saturate((U(c) - P.x) / max(P.y - P.x, .01)), 1 / P.z), c.a);
#elif NUM == 37      // Solarizar
    float4 c = L(uv); float3 r = U(c); return Pm(lerp(r, r > P.x ? 1 - r : r, P.y), c.a);
#elif NUM == 38      // De día a noche
    float4 c = L(uv); float3 r = U(c); float l = Lum(r); float3 n = lerp(l.xxx, r, .45) * float3(.22, .34, .72) * .8 + r * l * l * l * l * P.y * 1.3; return Pm(lerp(r, n, P.x), c.a);
#elif NUM == 39      // Mapa de color
    float4 c = L(uv); float l = Lum(U(c)) * P.y + t * P.z * .2; float3 w = K.rgb * (.55 + .45 * cos(6.283 * (l * .5 + float3(.5, .62, .78)))) * 1.25; return Pm(lerp(U(c), w, P.x), c.a);
#elif NUM == 40      // Ondas
    float2 d = Dir(P.w); float k = dot(uv * float2(asp, 1), d) * (60 - P.y * 54); return L(uv + float2(-d.y, d.x) / float2(asp, 1) * sin(k + t * P.z * 2) * P.x * .05);
#elif NUM == 41      // Agua
    float s = 26 - P.y * 22; float2 p = uv * float2(asp, 1) * s; float2 g = float2(Fbm(p + float2(t * P.z * .4, 3)) - Fbm(p + float2(.7 + t * P.z * .4, 3)), Fbm(p + float2(7, t * P.z * .35)) - Fbm(p + float2(7, .7 + t * P.z * .35))); float4 c = L(uv + g * P.x * .06); c.rgb += c.a * P.w * pow(saturate((g.x + g.y) * .8 + .1), 3) * 2; return c;
#elif NUM == 42      // Remolino
    float2 v = (uv - X.xy) * float2(asp, 1); float r = length(v) / (X.w * P.y * 1.4 + 1e-4), k = saturate(1 - r); return L(X.xy + Rot(v, k * k * P.x + (P.z ? t * P.z * k : 0)) / float2(asp, 1));
#elif NUM == 43      // Abombar o hundir
    float2 o = C(P.zw), v = (uv - o) * float2(asp, 1); float r = length(v) / (X.w * P.y * 1.4 + 1e-4); float k = r < 1 ? lerp(1, pow(max(r, 1e-4), P.x * 1.2 + (P.x < 0 ? P.x * .3 : 0)), 1 - r) : 1; return L(o + v * (P.x > 0 ? k : 1 / max(k, .05)) / float2(asp, 1));
#elif NUM == 44      // Ojo de pez
    float2 v = (uv - X.xy) / X.zw; float r2 = dot(v, v); return Lz(X.xy + v * (1 + P.x * r2 * .35) / (1 + P.x * .2) * X.zw);
#elif NUM == 45      // Caleidoscopio
    float2 v = (uv - X.xy) * float2(asp, 1); float n = floor(P.x), a = atan2(v.y, v.x) + P.y * .0174533, w = 6.28318 / n, r = length(v) / P.w; a = abs(frac(a / w) * w - w / 2) + t * P.z * .15; float2 q = X.xy + float2(cos(a), sin(a)) * r / float2(asp, 1); return L(abs(frac(q * .5) * 2 - 1) * -1 + 1);
#elif NUM == 46      // Espejo
    float2 v = (uv - X.xy) / X.zw * .5 + .5; float m = floor(P.x); if (m == 0 && v.x > P.y) v.x = 2 * P.y - v.x; if (m == 1 && v.x < P.y) v.x = 2 * P.y - v.x; if (m == 2 && v.y > P.y) v.y = 2 * P.y - v.y; if (m == 3 && v.y < P.y) v.y = 2 * P.y - v.y; return L(X.xy + (v * 2 - 1) * X.zw);
#elif NUM == 47      // Perspectiva
    float2 v = (uv - X.xy) / X.zw / P.z; float w = 1 + v.y * P.x * .7 + v.x * P.y * .7; return w <= .05 ? 0 : Lz(X.xy + v / w * X.zw);
#elif NUM == 48      // Cristal labrado
    float2 p = uv * float2(asp, 1) * (70 - P.y * 62), i = floor(p); float2 o = float2(h2(i), h2(i + 9.1)) - .5, f = frac(p) - .5; return L(uv + (o * .6 + f * dot(f, f) * 2) * P.x * .09 / float2(asp, 1));
#elif NUM == 49      // Calor
    float2 p = uv * float2(asp, 1) * (38 - P.z * 30); float n = Fbm(p + float2(0, t * P.y * 1.8)) - .5, m = Fbm(p * 1.7 + float2(4, t * P.y * 2.3)) - .5; return L(uv + float2(n, m * .6) * P.x * .035);
#elif NUM == 50      // Temblor de cámara
    float k = t * P.y * 6; float2 o = float2(Noise(float2(k, 1)) - .5, Noise(float2(k, 9)) - .5) * P.x * .08 * lerp(1, Y.x * 1.6, P.z); return L(uv + o);
#elif NUM == 51      // Viento (plantas, pelo, tela)
    float h = lerp(1, saturate((X.y + X.w - uv.y) / (2 * X.w)), P.w), k = t * P.y; float n = sin(k * 1.7 + uv.x * (14 - P.z * 11)) * .6 + sin(k * 2.9 + uv.y * (18 - P.z * 13) + 1) * .3 + Noise(float2(k * .8, uv.x * 5)) * .5 - .25; return L(uv + float2(n, abs(n) * -.15) * h * h * P.x * .06);
#elif NUM == 52      // Mundo en túnel
    float2 v = (uv - .5) * float2(asp, 1); float r = length(v) + 1e-3, a = atan2(v.y, v.x) / 6.28318 + t * P.z * .05; float2 q = float2(a * 2, P.x * .35 / r + t * P.y * .12); float4 c = L(abs(frac(q * .5) * 2 - 1)); c.rgb *= smoothstep(0, .28, r); return c;
#elif NUM == 53      // Repetir
    float2 v = ((uv - X.xy) / X.zw * .5 + .5) * floor(P.x) + float2(P.z, P.w) * t * .25; float2 f = P.y > .5 ? abs(frac(v * .5) * 2 - 1) : frac(v); return L(X.xy + (f * 2 - 1) * X.zw);
#elif NUM == 54      // Desplazar sin fin
    float2 v = (uv - X.xy) / X.zw * .5 + .5; v = frac(v - float2(P.x, P.y) * t * .1); return L(X.xy + (v * 2 - 1) * X.zw);
#elif NUM == 55      // Ondas del ratón
    float2 v = (uv - Z.xy) * float2(asp, 1); float d = length(v), k = exp(-d * d / (P.x * P.x) * 4) * Z.z; return L(uv + v / max(d, 1e-3) * sin(d * 70 - t * 7) * k * P.y * .02);
#elif NUM == 56      // Lupa del ratón
    float2 v = (uv - Z.xy) * float2(asp, 1); float d = length(v) / P.x, k = smoothstep(1, .82, d) * Z.z; float4 c = L(Z.xy + v / lerp(1, P.y, k * (1 - d * d * .35)) / float2(asp, 1)); c.rgb += c.a * smoothstep(.08, 0, abs(d - .94)) * .35 * Z.z; return c;
#elif NUM == 57      // Gotas en el cristal
    float2 g = 0; float w = 0; [loop] for (int k = 0; k < 3; k++) { float s = (9 + k * 7) * (1.7 - P.y * 1.2); float2 p = uv * float2(asp, 1) * float2(s, s * .55); float col = floor(p.x), sp = .3 + h1(col * 7.1 + k) * .9; p.y -= t * P.z * sp * .35 + h1(col + k * 3) * 9; float2 i = floor(p), f = frac(p) - .5; float r = h2(i + k * 11); if (r < P.x * .75) { float2 o = float2(h2(i + 3) - .5, h2(i + 5) - .5) * .5; float2 v = (f - o) * float2(1, 1.7); float d = length(v) / (.12 + .16 * h2(i + 8)); float m = smoothstep(1, .75, d); g += -v * m * 2.2; w = max(w, m); float tr = smoothstep(.09, .02, abs(f.x - o.x)) * step(f.y, o.y) * smoothstep(-.5, .1, f.y) * .5; w = max(w, tr); } } float4 c = 0; [loop] for (int j = 0; j < 9; j++) { float a = j * .698; c += L(uv + g * .16 + float2(cos(a), sin(a)) * P.w * (1 - w) * 13 * px * S.zw); } c /= 9; c.rgb += c.a * (P.w * .10 * (1 - w) + pow(saturate(dot(g, float2(-.8, -1))), 3) * 1.4); return c;
#elif NUM == 58      // Zoom que respira
    float k = 1 + P.x * .18 * lerp(.5 + .5 * sin(t * P.y), Y.x * 1.5, P.z); return L(X.xy + (uv - X.xy) / k);
#elif NUM == 59      // Agua por encima
    float n = 22 - P.y * 17; float2 p = uv * float2(asp, 1) * n, g; float k = t * P.z * .6; g = .7 * sin(p.yx * 1.1 + float2(k, 1.7 - k * .8)); g += .42 * sin((p + g).yx * 1.9 + float2(2.1 - k * 1.1, k * .9)); g += .2 * sin((p + g).yx * 4.3 + float2(k * 2.1, 4 - k * 1.7)); float2 q = p + g; float y = uv.y - (1 - P2.x) * 1.03 + .03 - .005 * g.y, a = (P2.x >= 1 ? 1 : smoothstep(0, .004, y)) * P.x; float4 b = L(uv + g * a * .075 / n / float2(asp, 1)); float3 w = .12 / (abs(cos(q.x) + cos(q.y) + float3(-.03, 0, .03)) + .12); w *= w * P.w * (.7 + .3 * sin(p.x * .7 + p.y * .5 + k)); float s = (P2.x < 1) * exp(-abs(y) * 260) * .5; b.rgb = min(b.rgb * lerp(1, K.rgb * (1 + w * 1.5), a) + b.a * a * (K.rgb * (.03 + w * .14) + s), b.a); return b;
#elif NUM == 60      // Profundidad con el ratón
    if (P2.z < 1.5) { bool f = P2.z < .5; float2 d = (f ? float2(1, .1) : float2(-.1, 1)) * 17 * px * S.zw; float l = 0, v = 0, s = 0, n; [unroll] for (int i = -3; i <= 3; i++) { n = Lum(L(uv + d * i).rgb); s += n * (4 - abs(i)); if (i > -3) v += min(abs(n - l), .1); l = n; } return float4((f ? s * .045 + v * .3 : s / 16).xxx, 1); } float z = lerp(uv.y, L(uv).r * 1.3, P.y * .4) - .5; float2 o = (Z.xy - .5) * Z.z * 2 + float2(sin(t * P.w * .5), .5 * sin(t * P.w * .37 + 1)) * P.z * lerp(1, .4, Z.z); return I1.SampleLevel(S0, X.xy + (uv - X.xy) * (1 - P.x * .08) - clamp(o, -1.4, 1.4) * clamp(z, -.55, .55) * P.x * .05, 0);
#elif NUM == 61      // Brisa en lo detallado
    if (P2.z < 1.5) { bool f = P2.z < .5; float2 d = (f ? float2(1, .25) : float2(-.25, 1)) * 8 * px * S.zw; float l = 0, v = 0, s = 0, n; [unroll] for (int i = -3; i <= 3; i++) { n = Lum(L(uv + d * i).rgb); s += n; if (i > -3) v += min(abs(n - l), .12); l = n; } return float4((f ? v * 1.4 : s / 7).xxx, 1); } float m = smoothstep(P.z * .5, P.z * .5 + .3, L(uv).r), k = t * P.y; float2 a = Dir(P2.x), j = 1 - abs((uv - X.xy) / X.zw), q = uv * float2(asp, 1); m *= smoothstep(0, .07, min(j.x, j.y)); float u = dot(q, a), c = 40 - P.w * 30, g = .5 + .5 * sin(u * c * .17 - k * .9 + 1.7 * sin(q.y * 3 + k * .23)); float w = g * 1.4 - .3 + sin(k * 3.1 - u * c + g * 4) * .35 * g + sin(k * 5.3 + q.y * 31 - u * 17) * .15; return I1.SampleLevel(S0, uv - (a + float2(0, .25) * w) / float2(asp, 1) * w * m * P.x * .016, 0);
#elif NUM == 62      // Lago con reflejo
    float4 b = L(uv); float y = (uv.y - X.y) / X.w * .5 + .5, d = (y - P.y) / (1 - P.y); if (d <= 0) return b; float k = 1 / (d + .06), x = (uv.x - .5) * asp * k, q = t * P.w; float n = sin(k * 9 + q * 1.3 + sin(x * .9 + q * .4) * 1.5) * .5 + sin(k * 17 - q * 1.9 + x * 1.3) * .3 + sin(k * 31 + q * 2.7 - x * 2.1 + sin(x * 1.7) * 2) * .2; float h = P.z * d * (1.2 - d * .5), v = P.y - d * min(1 - P.y, P.y * .97); float2 r = float2(uv.x + n * h * .012, X.y + (v * 2 - 1) * X.w + n * h * .05 * X.w); float2 e = float2(0, h * .012); float4 c = (L(r) * 2 + L(r - e) + L(r + e)) / 4; c.rgb *= lerp(1, K.rgb * .85, .35 + .5 * d); c.rgb = min(c.rgb * (1 + n * P.z * .35) + c.a * K.rgb * pow(saturate(n), 6) * P.z * .25, c.a); return lerp(b, c, P.x * smoothstep(0, .012, d));
#elif NUM == 63      // Píxeles
    float s = 2 + P.x * P.x * 110; float2 g = s * px * S.zw; return L((floor(uv / g) + .5) * g);
#elif NUM == 64      // Puntos de imprenta
    float s = (4 + P.x * 34) * px; float2 p = Rot(uv * S.xy, P.y * .0174533) / s, c0 = Rot((floor(p) + .5) * s, -P.y * .0174533) * S.zw; float4 c = L(c0), b = L(uv); float r = sqrt(1 - Lum(U(c))) * .72; float k = smoothstep(r + 1.2 / s, r - 1.2 / s, length(frac(p) - .5)); return lerp(b, Pm(lerp(U(c) * .4 + .6, K.rgb, k), c.a), P.z);
#elif NUM == 65      // Mosaico de hexágonos
    float s = (6 + P.x * 90) * px; float2 p = uv * S.xy / s, r = float2(1, 1.7320508), h = r * .5, a = fmod(p + 100 * r, r) - h, b = fmod(p + h + 100 * r, r) - h, g = dot(a, a) < dot(b, b) ? a : b; float4 c = L((p - g) * s * S.zw); float d = .5 - max(abs(g.x), dot(abs(g), r * .5)); return lerp(Pm(K.rgb, c.a), c, smoothstep(P.y * .12, P.y * .12 + 1.5 / s, d));
#elif NUM == 66      // Pantalla de LED
    float s = (4 + P.x * 40) * px; float2 p = uv * S.xy / s; float4 c = L((floor(p) + .5) * s * S.zw); float2 f = abs(frac(p) - .5); float d = lerp(max(f.x, f.y), length(f), P.y), k = smoothstep(.46, .46 - 1.6 / s, d); c.rgb *= k * P.z; return c;
#elif NUM == 67      // Boceto a lápiz
    float4 b = L(uv); float e = saturate(Edge(uv, (.7 + P.y * 5) * px) * P.x); float2 q = uv * S.xy / px; float h = step(.5, frac((q.x + q.y) * .16)) * step(Lum(U(b)), .38) * .4 + step(.5, frac((q.x - q.y) * .16)) * step(Lum(U(b)), .2) * .35; e = saturate(e + h * (.6 + .4 * h2(floor(q)))); return lerp(b, Pm(lerp(float3(.97, .955, .92), K.rgb, e), b.a), P.z);
#elif NUM == 68      // Pintura al óleo
    float r = (1 + P.x * 5) * px; float3 best = 0; float bv = 1e9, al = L(uv).a; [loop] for (int q = 0; q < 4; q++) { float2 sg = float2(q & 1 ? 1 : -1, q & 2 ? 1 : -1); float3 m = 0, v = 0; [loop] for (int i = 0; i < 16; i++) { float3 c = L(uv + sg * float2(i & 3, i >> 2) * r * S.zw * .75).rgb; m += c; v += c * c; } m /= 16; v = abs(v / 16 - m * m); float s = v.r + v.g + v.b; if (s < bv) { bv = s; best = m; } } return float4(min(best, al), al);
#elif NUM == 69      // Cómic
    float4 b = L(uv); float3 r = U(b); float n = floor(P.x), l = max(Lum(r), 1e-3); r = r / l * (floor(l * n) + .5) / n; r = lerp(Lum(r).xxx, r, 1.35); float e = smoothstep(.25, .6, Edge(uv, (.8 + P.z * 4) * px) * P.y); return Pm(lerp(saturate(r), K.rgb, e), b.a);
#elif NUM == 70      // Tramado
    float s = 1 + floor(P.y * 9); float2 q = floor(uv * S.xy / (s * px)); float4 c = L((q + .5) * s * px * S.zw); uint2 u = (uint2)q & 3; const float M[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}; float n = floor(P.x) - 1; float3 r = U(c); r = lerp(r, Lum(r).xxx, P.z); return Pm(floor(r * n + (M[u.y * 4 + u.x] + .5) / 16) / n, c.a);
#elif NUM == 71      // Grabado
    float4 b = L(uv); float s = (3 + P.x * 14) * px, l = Lum(U(b)); float2 p = Rot(uv * S.xy, P.z * .0174533) / s; float w = abs(frac(p.y + sin(p.x * .07) * .8) - .5) * 2; float k = smoothstep(l * 1.05 - .12, l * 1.05 + .12, w * P.y + .02); return Pm(lerp(K.rgb, float3(.96, .93, .86), 1 - k * saturate(1.2 - l)), b.a);
#elif NUM == 72      // Vidriera
    float s = 46 - P.x * 40; float2 p = uv * float2(asp, 1) * s, i = floor(p), at = 0; float d1 = 9, d2 = 9; [loop] for (int y = -1; y <= 1; y++) [loop] for (int x = -1; x <= 1; x++) { float2 o = i + float2(x, y) + .5 + (float2(h2(i + float2(x, y)), h2(i + float2(x, y) + 5.7)) - .5) * .85; float d = length(p - o); if (d < d1) { d2 = d1; d1 = d; at = o; } else d2 = min(d2, d); } float4 c = L(at / s / float2(asp, 1)); c.rgb *= 1.15 + .2 * (d1 - .4); return lerp(Pm(K.rgb, c.a), c, smoothstep(P.y * .16, P.y * .16 + .05, d2 - d1));
#elif NUM == 73      // Bajo poligonaje
    float s = 40 - P.x * 35; float2 p = uv * float2(asp, 1) * s; p.x += p.y * .5; float2 i = floor(p), f = frac(p); float u = f.x + f.y > 1; float2 c = i + (u ? .667 : .333); c.x -= c.y * .5; float4 r = L(c / s / float2(asp, 1)); r.rgb *= 1 + (h2(i + u * 13) - .5) * P.y; r.rgb = min(r.rgb, r.a); return r;
#elif NUM == 74      // Acuarela
    float4 b = L(uv), s = 0, c; float2 q = uv * S.xy / px, o = sin(q.yx * .023 + 2 * sin(q * .011)), d; float h = h2(q), g = .5 * h + .25 + .25 * sin(q.x * .9 + 2 * sin(q.y * .31)) * sin(q.y * 1.1 + 2 * sin(q.x * .27)), l, n = 1, x = 0, k = (1 + P.y * 3.6) * px; sincos(h * 6.283, d.x, d.y); [unroll] for (int i = 0; i < 5; i++) { c = L(uv + (o * 1.3 + d * sqrt(i + .6)) * k * S.zw); s += c; l = Lum(c.rgb); n = min(n, l); x = max(x, l); d = float2(-.737 * d.x - .675 * d.y, .675 * d.x - .737 * d.y); } s /= 5; float3 r = U(s); l = Lum(r); r = lerp(l.xxx, sqrt(max(r, 0)) * (.25 + .75 * r) + r * .08, 1.25) * (1.02 + .05 * sin(q.x * .005 + o.y) * sin(q.y * .006 + o.x)) * (1 - smoothstep(.05, .5, x - n) * P.w * .45); r = lerp(r, 1, smoothstep(.5, 1, l + (g - .5) * .4) * .35) * (1 - (g - .35) * P.z * .3); return lerp(b, Pm(saturate(r), s.a), P.x);
#elif NUM == 75      // Aberración cromática
    float2 v = uv - .5, d = lerp(float2(1, 0) * .5, v * dot(v, v) * 4, P.y) * P.x * .05; float4 a = L(uv + d), b = L(uv), c = L(uv - d); return float4(a.r, b.g, c.b, max(b.a, max(a.a, c.a)));
#elif NUM == 76      // Fallo digital
    float k = floor(t * P.y * 9), row = floor(uv.y * (6 + P.z * 60)), r = h2(float2(row, k)), on = step(1 - P.x * .45, h2(float2(k, 3))) ; float o = (r - .5) * step(.72, h2(float2(row, k + 7))) * P.x * .22 * on; float2 q = uv + float2(o, 0); float s = P.x * .012 * (on * 2 + .4); float4 a = L(q + float2(s, 0)), b = L(q), c = L(q - float2(s, 0)); float4 z = float4(a.r, b.g, c.b, max(b.a, max(a.a, c.a))); z.rgb += z.a * on * step(.985, h2(float2(floor(uv.y * 90), k))) * .4; return z;
#elif NUM == 77      // Cinta de vídeo
    float k = t * P.z; float w = (Noise(float2(uv.y * 90, k * 9)) - .5) * .006 + smoothstep(.04, 0, abs(uv.y - frac(k * .11))) * .03 * (Noise(float2(uv.y * 300, k * 40)) - .3); float2 q = uv + float2(w * P.x, 0); float4 b = L(q); float s = P.x * .006; float3 r = float3(L(q + float2(s, 0)).r, b.g, L(q - float2(s * 1.4, 0)).b); r = lerp(r, Lum(r).xxx, .18 * P.x); r += (h2(float2(floor(uv.x * S.x / (3 * px)), floor(uv.y * S.y / (2 * px)) + floor(k * 24) % 89)) - .5) * P.y * .22 * b.a; r *= 1 - .10 * P.x * (.5 + .5 * sin(uv.y * S.y / px * 2.1)); return float4(max(r, 0), b.a);
#elif NUM == 78      // Tele de tubo
    float2 v = (uv - X.xy) / X.zw; v *= 1 + P.x * .16 * float2(v.y * v.y, v.x * v.x); float2 q = X.xy + v * X.zw; float4 c = Lz(q); float2 m = q * S.xy / px; c.rgb *= lerp(1, .55 + .45 * sin(m.y * 2.0944), P.y) * P.z; float c3 = fmod(floor(m.x), 3); c.rgb *= lerp(1, float3(c3 == 0 ? 1.15 : .85, c3 == 1 ? 1.15 : .85, c3 == 2 ? 1.15 : .85), P.y); float e = smoothstep(1, .96, max(abs(v.x), abs(v.y))); c.rgb *= e * (1 - .35 * dot(v, v) * P.x); return float4(c.rgb, max(c.a, 0));
#elif NUM == 79      // Líneas de barrido
    float4 c = L(uv); float s = (2 + P.x * 22) * px; c.rgb *= 1 - P.y * (.5 + .5 * sin((uv.y * S.y / s + t * P.z * .6) * 6.28318)); return c;
#elif NUM == 80      // Grano
    float4 c = L(uv); float s = (1 + P.y * 5) * px; float2 q = floor(uv * S.xy / s) + floor(t * 24) % 97 * 7.3; float3 n = float3(h2(q), h2(q + 1.7), h2(q + 3.9)) - .5; n = lerp(n.xxx, n, P.z); c.rgb = max(0, c.rgb + n * P.x * .35 * c.a * (1.2 - Lum(c.rgb))); return c;
#elif NUM == 81      // Viñeta
    float4 c = L(uv); float d = length((uv - X.xy) / X.zw * .72); float k = smoothstep(P.y - P.z * .5, P.y + P.z * .5, d) * P.x; c.rgb = lerp(c.rgb, K.rgb * c.a, k); return c;
#elif NUM == 82      // Holograma
    float k = t * P.z, j = step(.96, Noise(float2(k * 5, 2))) * .02; float4 c = L(uv + float2(j * sin(uv.y * 60), 0)); float l = Lum(U(c)), e = Edge(uv, 1.5 * px); float s = lerp(1, .55 + .45 * sin(uv.y * S.y / px * .9 - k * 6), P.y); float3 h = K.rgb * (l * 1.1 + .12 + e * .8) * s * (.88 + .12 * sin(k * 31)) + K.rgb * smoothstep(.03, 0, abs(frac(uv.y - k * .13) - .5)) * .35; float4 r = float4(h * c.a, c.a * .75 * s); return lerp(c, r, P.x);
#elif NUM == 83      // Consola de bolsillo
    float s = (2 + P.x * 14) * px; float2 q = floor(uv * S.xy / s); float4 c = L((q + .5) * s * S.zw); uint2 u = (uint2)q & 1; float d = (u.x ^ u.y ? .5 : u.x ? .75 : 0) - .37; float l = saturate((Lum(U(c)) - .5) * P.y + .5); l = floor(saturate(l + d * .28) * 3.999) / 3; float2 f = frac(uv * S.xy / s); return Pm(K.rgb * lerp(.16, 1, l) * (1 - .12 * (max(f.x, f.y) > .88)), c.a);
#elif NUM == 84      // Interferencias
    float4 c = L(uv); float k = floor(t * P.y * 24) % 97; float n = h2(floor(uv * S.xy / (2 * px)) + k * 3.1), b = smoothstep(.4, 1, Noise(float2(uv.y * 5 - t * P.y, k * .2))); c.rgb = lerp(c.rgb, n.xxx * c.a, saturate(P.x * (.35 + b))); return c;
#elif NUM == 85      // Difuminar los bordes
    float4 c = L(uv); float2 v = abs((uv - X.xy) / X.zw); float d = lerp(max(v.x, v.y), length(v) * lerp(.95, 1, P.z), P.y); return c * smoothstep(1, 1 - P.x - .002, d);
#elif NUM == 86      // Disolver
    float4 c = L(uv); float n = Fbm(uv * float2(asp, 1) * (40 - P.y * 34)) * .85 + h2(floor(uv * S.xy / (3 * px))) * .15, d = n - P.x * 1.08 + .04; float k = smoothstep(0, .03, d), e = smoothstep(.12 * P.z + .001, 0, d) * k * step(.001, P.x); return c * k + float4(K.rgb * e * c.a * 1.6, 0);
#elif NUM == 87      // Aparecer barriendo
    float4 c = L(uv); float k = dot((uv - X.xy) / X.zw, Dir(P.y)) * .5 / 1.0 + .5; float e = P.z * .5 + .004; return c * smoothstep(P.x * (1 + 2 * e) - e + e, P.x * (1 + 2 * e) - e - e, k);
#elif NUM == 88      // Persianas
    float4 c = L(uv); float k = frac(dot((uv - X.xy) / X.zw, Dir(P.z)) * .5 * floor(P.y)); return c * smoothstep(P.x + .02, P.x - .02, k + (P.x >= 1 ? -1 : 0));
#elif NUM == 89      // Parpadeo
    float a = .5 + .5 * sin(t * P.x * 5), b = Noise(float2(t * P.x * 6, 4)); return L(uv) * lerp(P.y, 1, lerp(a, b, P.z));
#elif NUM == 90      // Reflejo en el suelo
    float4 c = L(uv); float base = X.y + X.w, d = (uv.y - base) / (2 * X.w) - P.y * .3; if (d > 0 && d < P.z) { float4 r = L(float2(uv.x, base - d * 2 * X.w)) * P.x * pow(saturate(1 - d / P.z), 1.6); c += r * (1 - c.a); } return c;
#elif NUM == 91      // Eco (copias)
    float4 c = 0; float n = floor(P.x); [loop] for (int i = 0; i <= 8; i++) if (i <= n) { float4 q = L(uv - Dir(P.z) * i * P.y * 70 * px * S.zw) * pow(max(1 - P.w, 1e-3), i * .7); c += q * (1 - c.a); } return c;
#elif NUM == 92      // Ritmo de la música
    return L(uv) * saturate(P.x + lerp(Y.x, Y.z, P.y) * 1.3);
#elif NUM == 93      // Niebla que aparta el ratón
    float4 b = L(uv); float k = t * P.w * .2, n = 0, a = .5; float2 q = uv * float2(asp, 1), v = q - Z.xy * float2(asp, 1); v += .12 * P.y * sin(v.yx * 9 / P.y + float2(k * 5, 2 - k * 4)); float h = exp(-dot(v, v) / (P.y * P.y) * 2.5) * Z.z; q = (q - v * h * .7) * (11 - P.z * 9) * float2(.6, 1.2) + float2(k, 0); [unroll] for (int i = 0; i < 4; i++) { n += a * sin(q.x + 1.5 * sin(q.y * .9 + k * .6 * i + i)); q = float2(q.x * 1.2 - q.y * 1.5, q.x * 1.5 + q.y * 1.2) + 2.3; a *= .55; } n = smoothstep(-.55, .75, n + (uv.y - .45) * P2.x * 1.6) * (1 - h) * (1 + h * 1.5); b.rgb = lerp(b.rgb, K.rgb * b.a * (.82 + .18 * n), saturate(n * P.x * 1.25)); return b;
#elif NUM == 94      // Dejar solo un color
    float4 c = L(uv); float3 r = U(c); float l = Lum(r); float3 a = r - l, b = K.rgb - Lum(K.rgb); float k = dot(a, b) / max(length(a) * length(b), 1e-4); k = smoothstep(1 - P.x - P.y * .5 - .001, 1 - P.x + P.y * .5 + .001, k) * smoothstep(.03, .1, length(a)); return Pm(lerp(r, l.xxx, P.z * (1 - k)), c.a);
#elif NUM == 95      // Degradado de color
    float4 c = L(uv); float3 r = U(c); float k = dot((uv - X.xy) / X.zw, Dir(P.y)) * .5 + .5; if (P.w > 0) k = abs(frac(k * .5 + t * P.w * .1) * 2 - 1); float3 g = lerp(K.rgb, saturate(Hue(K.rgb, P.z * .0174533)), saturate(k)); return Pm(lerp(r, g * lerp(Lum(r), 1, P2.x), P.x), c.a);
#elif NUM == 96      // Luz de ventana
    float4 c = L(uv); float2 q = Rot((uv - .5) * float2(asp, 1), -P.z * .0174533); q.x += sin(t * .25) * .06 * P2.x; float s = .04 + P.w * .3; float k = smoothstep(.42, .42 - s, abs(frac(q.y * floor(P.y)) - .5)) * smoothstep(.5, .5 - s * .4, abs(q.x)) * smoothstep(.42, .42 - s * .4, abs(q.y)) * smoothstep(.012, .012 + s * .12, abs(q.x)); c.rgb = c.rgb * lerp(1, .42, P.x) * (1 + K.rgb * k * P.x * 3.2) + K.rgb * k * P.x * .07 * c.a; return c;
#elif NUM == 97      // Luz que recorre el borde
    float4 b = L(uv); float w = (1 + P.y * 22) * px, e = 0; [loop] for (int i = 0; i < 24; i++) { float a = i * .5236, r = i < 12 ? w : w * .45; e += L(uv + float2(cos(a), sin(a)) * r * S.zw).a; } e = saturate(e / 9) * (1 - b.a); float2 h = X.zw * S.xy, q = abs((uv - X.xy) * S.xy) - h; e = max(e, b.a * smoothstep(-w, 0, max(q.x, q.y))); float2 v = (uv - X.xy) / X.zw; float k = frac(atan2(v.y, v.x) / 6.28318 - t * P.z * .12); k = saturate((k - 1 + P.w) / P.w); k *= k; return float4(b.rgb + K.rgb * e * k * P.x, max(b.a, saturate(e * k * P.x)));
#elif NUM == 98      // Tela que ondea
    float2 v = (uv - X.xy) / X.zw * .5 + .5; float h = saturate(v.x), k = v.x * (16 - P.z * 12) - t * P.y * 3 + v.y * 1.4; float2 q = uv + float2(cos(k) * .012, sin(k) * .08) * h * P.x * X.zw * 2; float4 c = Lz(q); c.rgb *= 1 + cos(k) * h * .5 * P.w; return c;
#elif NUM == 99      // Curvar en arco
    float2 v = (uv - X.xy) / X.zw; v.y = v.y * (1 + abs(P.x) * .7) + P.x * .7 * (.5 - v.x * v.x); return Lz(X.xy + v * X.zw);
#elif NUM == 100      // Hecho de letras
    float s = (8 + P.x * 34) * px; float2 g = uv * S.xy / s, id = floor(g); float4 c = L((id + .5) * s * S.zw); float l = Lum(U(c)); int n = l < .06 ? 0 : l < .15 ? 4096 : l < .25 ? 65600 : l < .36 ? 332772 : l < .48 ? 15255086 : l < .6 ? 23385164 : l < .72 ? 15252014 : l < .85 ? 13199452 : 11512810; float2 p = floor((frac(g) * 2 - 1) * float2(-4, 4) + 2.5); float k = 0; if (p.x >= 0 && p.x <= 4 && p.y >= 0 && p.y <= 4) k = float((n >> int(p.x + 5 * p.y)) & 1); float3 r = lerp(K.rgb * (.35 + .65 * l), U(c) * 1.25 + .05, P.y); return Pm(r * max(k, P.z), c.a);
#elif NUM == 101      // Bloques de construcción
    float s = (14 + P.x * 70) * px; float2 g = uv * S.xy / s, f = frac(g) - .5; float4 c = L((floor(g) + .5) * s * S.zw); float d = length(f), e = 2.2 / s, r = dot(f / max(d, 1e-3), float2(-.7, -.7)) * smoothstep(.07 + e, .02, abs(d - .31)); float2 w = smoothstep(.5 - .05 - e, .5, abs(f)) * sign(f); r -= (w.x + w.y) * .5; r += smoothstep(.31, .31 - e, d) * .12 - .30 * smoothstep(.10, 0, length(f - .09) - .31) * step(.33, d); c.rgb = max(c.rgb * (1 + r * P.y) + max(r, 0) * P.y * .10 * c.a, 0); return c;
#elif NUM == 102      // Papel arrugado
    float2 p = uv * float2(asp, 1) * (12 - P.y * 9); float3 h = 0; [loop] for (int k = 0; k < 3; k++) { float2 o = p + (k == 1 ? float2(.03, 0) : k == 2 ? float2(0, .03) : 0); float2 q = o + float2(Noise(o * .9), Noise(o * .9 + 8)) * 1.6; float v = abs(Noise(q) - .5) + .5 * abs(Noise(q * 2.1 + 3) - .5) + .25 * abs(Noise(q * 4.3 + 9) - .5); if (k == 0) h.x = v; else if (k == 1) h.y = v; else h.z = v; } float l = dot(h.yz - h.x, float2(-.7, -.7)) * 9; float4 c = L(uv + (h.yz - h.x) * .05 * P.x); c.rgb *= 1 + clamp(l, -.7, .7) * P.x + (h2(floor(uv * S.xy / px)) - .5) * P.z * .25; return c;
#elif NUM == 103      // Fugas de luz
    float4 c = L(uv); float s = step(.5, uv.x), e = pow(saturate(abs(uv.x - .5) * 2), 4.2 - P.y * 3.4), n = Fbm(float2(uv.y * 1.5 + t * P.z * .07, t * P.z * .11 + s * 7.3)), k = saturate(smoothstep(.32, .78, n) * e * P.x * 1.7); float3 g = lerp(K.rgb, saturate(Hue(K.rgb, -.75)), Noise(float2(uv.y * 2.3 - t * P.z * .05, s * 5 + 2))); c.rgb += g * k * max(c.a - c.rgb * .6, 0); return c;
#elif NUM == 104      // Película antigua
    float f = floor(t * 14); float4 c = L(uv + (float2(h1(f), h1(f + 3)) - .5) * .006 * P.x); float3 r = U(c); float l = Lum(r); r = lerp(r, float3(l * 1.1 + .05, l * .93 + .03, l * .72), P2.x) * (1 - P.w * .35 * h1(f + 11)); [loop] for (int i = 0; i < 3; i++) { float s = floor(t * 2.3 + i * .37), x = h1(s * 3.1 + i * 7.7) + .002 * sin(uv.y * 9 + f); r = lerp(r, h1(s + i * 5.1) > .4 ? .9 : .05, step(h1(s * 1.7 + i * 2.3), P.y) * smoothstep(1.7, .2, abs(uv.x - x) * S.x / px) * .5); } float2 q = uv * float2(asp, 1) * 9, id = floor(q); float h = h2(id + f * 1.37); float2 o = float2(h2(id + f), h2(id + f + 5)) * .7 + .15; r = lerp(r, h > .985 ? .95 : .04, step(1 - P.z * .12, h) * smoothstep(.06, .03, length(frac(q) - o) * (.6 + .9 * Noise(q * 7)))); return Pm(r, c.a);
#elif NUM == 105      // Escarcha en los bordes
    float2 v = (uv - X.xy) / X.zw, p = uv * float2(asp, 1) * (16 - P.y * 11); float n = Fbm(p), r = abs(Noise(p * 2.3 + n * 4) - .5) * 2, w = abs(Noise(p * 5.1 - n * 5) - .5) * 2; float d = max(abs(v.x), abs(v.y)) * .6 + length(v) * .4, k = smoothstep(1.28 - P.x * 1.05, 1.5 - P.x * .75, d + (n - .5) * .7) * P.z; float4 c = L(uv + (float2(r, w) - .5) * .035 * k); float i = (.35 + .4 * (1 - r) * (1 - r) + .4 * pow(1 - w, 4)) * k; c.rgb = lerp(c.rgb, K.rgb * c.a, saturate(i)); return c;
#elif NUM == 106      // Marco y esquinas redondas
    float2 h = X.zw * S.xy; float m = min(h.x, h.y), r = P.x * m, w = P.y * m * .4, g = P.z * m * .4; float2 q = abs((uv - X.xy) * S.xy) - h + r; float d = length(max(q, 0)) + min(max(q.x, q.y), 0) - r; float i = saturate(.5 - d); float4 b = L(uv) * i; float k = w > .01 ? saturate(w * .5 - abs(d + g + w * .5) + .5) * i : 0; return lerp(b, float4(K.rgb, 1), k);
#elif NUM == 107      // Desvanecer hacia un lado
    float4 c = L(uv); float k = dot((uv - X.xy) / X.zw, Dir(P.y)) * .5 + .5, e = 1 - P.x; return c * (1 - smoothstep(e - P.z * .5 - .001, e + P.z * .5 + .001, k));
#elif NUM == 108      // Hecho por ti
    return L(uv);
#endif
}

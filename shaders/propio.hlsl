// Lo que rodea a un efecto o generador hecho por el usuario. Se compila en su PC, con lo que haya escrito en lugar de las marcas.
cbuffer Propio : register(b3) { float4 E; float4 M; float4 R; float4 H; float4 D; float4 S; float4 G; float4 G2; float4 V[6]; float4 B[16]; };      // E: tiempo, vuelta, aspecto, imagen; S: medidas y su inversa; G: giro, tamaño y centro; G2: opacidad, suma luz, es efecto
Texture2D<float4> Ahora : register(t0); SamplerState Muestra : register(s0);
float Azar(float2 p) { return frac(sin(dot(frac(p / 977) * 977, float2(127.1, 311.7))) * 43758.5453); }
float Ruido(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(lerp(Azar(i), Azar(i + float2(1, 0)), f.x), lerp(Azar(i + float2(0, 1)), Azar(i + 1), f.x), f.y); }
float Ruido3(float3 p) { float z = floor(p.z), f = frac(p.z); f = f * f * (3 - 2 * f); return lerp(Ruido(p.xy + z * 37.3), Ruido(p.xy + (z + 1) * 37.3), f); }
float Nubes(float2 p) { float v = 0, w = .5; [loop] for (int i = 0; i < 5; i++) { v += Ruido(p) * w; p = float2(p.x * 1.6 - p.y * 1.2, p.x * 1.2 + p.y * 1.6) + 3.7; w *= .5; } return v; }
float Nubes3(float3 p) { float v = 0, w = .5; [loop] for (int i = 0; i < 4; i++) { v += Ruido3(p) * w; p = p * 2.03 + 5.1; w *= .5; } return v; }
float Celdas(float2 p) { float2 g = floor(p); float d = 9; [loop] for (int y = -1; y <= 1; y++) [loop] for (int x = -1; x <= 1; x++) { float2 n = g + float2(x, y); float h = Azar(n); d = min(d, length(p - n - .5 - .42 * float2(sin(E.x * .6 + h * 40), cos(E.x * .5 + h * 71)))); } return d; }
float2 Gira(float2 v, float a) { float s, c; sincos(a * .01745329, s, c); return float2(v.x * c - v.y * s, v.x * s + v.y * c); } float3 GiraX(float3 p, float a) { p.yz = Gira(p.yz, a); return p; } float3 GiraY(float3 p, float a) { p.xz = Gira(p.xz, a); return p; } float3 GiraZ(float3 p, float a) { p.xy = Gira(p.xy, a); return p; }
float3 Tinta(float c) { uint v = (uint)clamp(c, 0, 16777215); return float3(v >> 16 & 255, v >> 8 & 255, v & 255) / 255.0; } float3 Tono(float h, float s, float v) { float3 k = frac(h / 360 + float3(0, 2.0 / 3, 1.0 / 3)); return v * lerp(1, saturate(abs(k * 6 - 3) - 1), s); } float3 Paleta(float t, float3 a, float3 b, float3 c) { t = frac(t) * 3; return t < 1 ? lerp(a, b, t) : t < 2 ? lerp(b, c, t - 1) : lerp(c, a, t - 2); }
#define UNO(N, X) float N(float x) { return X; } float2 N(float2 x) { return X; } float3 N(float3 x) { return X; } float4 N(float4 x) { return X; }
#define DOS(N, X) float N(float a, float b) { return X; } float2 N(float2 a, float2 b) { return X; } float3 N(float3 a, float3 b) { return X; } float4 N(float4 a, float4 b) { return X; }
UNO(Nada, (abs(x) < 1e-6 ? 1e-6 : x)) UNO(Raiz, sqrt(max(x, 0))) UNO(Expo, exp(min(x, 60))) UNO(Loga, log(max(x, 1e-9))) UNO(Asen, asin(clamp(x, -1, 1))) UNO(Acos, acos(clamp(x, -1, 1))) DOS(Resto, a - b * floor(a / (abs(b) < 1e-6 ? 1e-6 : b))) DOS(Eleva, pow(max(abs(a), 1e-9), b))
#define TRES(T) T Suave(T a, T b, T x) { T d = b - a; d = abs(d) < 1e-6 ? 1e-6 : d; T u = saturate((x - a) / d); return u * u * (3 - 2 * u); } T Reescala(T v, T a, T b, T c, T d) { T e = b - a; return c + (d - c) * (v - a) / (abs(e) < 1e-6 ? 1e-6 : e); }
TRES(float) TRES(float2) TRES(float3) TRES(float4)
float Banda(float k) { uint i = (uint)clamp(k, 0, 63); return B[i / 4][i % 4]; }
float3 Foto(float u, float v) { float4 c = Ahora.SampleLevel(Muestra, float2(u, v), 0); return c.rgb / max(c.a, 1e-4); } float Opaco(float u, float v) { return Ahora.SampleLevel(Muestra, float2(u, v), 0).a; } float3 Foto(float2 p) { return Foto(p.x, p.y); } float Opaco(float2 p) { return Opaco(p.x, p.y); } float Angulo(float2 p) { return atan2(p.y, p.x) * 57.29578; }
// Figuras en 3D: la distancia de un punto a cada una. El 4D es un fractal de cuatro dimensiones cortado por la nuestra.
float Bola(float3 p, float r) { return length(p) - r; } float Cubo(float3 p, float3 b, float r) { float3 q = abs(p) - b + r; return length(max(q, 0)) + min(max(q.x, max(q.y, q.z)), 0) - r; } float Rosco(float3 p, float a, float b) { return length(float2(length(p.xz) - a, p.y)) - b; } float Tubo(float3 p, float r, float h) { float2 d = abs(float2(length(p.xz), p.y)) - float2(r, h); return min(max(d.x, d.y), 0) + length(max(d, 0)); } float Llano(float3 p, float h) { return p.y - h; }
float Une(float a, float b, float k) { if (k <= 0) return min(a, b); float h = saturate(.5 + .5 * (b - a) / k); return lerp(b, a, h) - k * h * (1 - h); } float Corta(float a, float b) { return max(a, -b); } float3 Repite(float3 p, float s) { s = max(s, .01); return p - s * round(p / s); }
float Fractal4(float3 p, float w) { float4 z = float4(p, 0), c = .45 * cos(float4(.5, 3.9, 1.4, 1.1) + w * float4(1.2, 1.7, 1.3, 2.5)) - float4(.3, 0, 0, 0); float md = 1, m = dot(z, z); [loop] for (int i = 0; i < 10; i++) { md *= 4 * m; z = float4(z.x * z.x - dot(z.yzw, z.yzw), 2 * z.x * z.yzw) + c; m = dot(z, z); if (m > 4) break; } return .25 * sqrt(m / max(md, 1e-9)) * log(max(m, 1e-9)); }
//@funciones
#ifdef FORMA
float Hasta(float3 p, float2 q, float2 uv) { return FORMA(p); }
float3 Cielo(float3 d, float3 c) { float3 s = normalize(float3(-.5, .7, -.45)); return lerp(c * .55, c * 1.5 + .05, saturate(d.y * .6 + .45)) + pow(saturate(dot(d, s)), 40) * .6 + pow(saturate(dot(d, s)), 6) * .12; }
// Avanza por el rayo hasta tocar la figura y la ilumina: sol con sombra suave, cielo, huecos oscuros y un reflejo.
float3 Mira(float2 q, float3 col, float3 back, float far_, float turn, float up) {
    float2 uv = q; float3 o = float3(0, 0, -far_); o = GiraX(o, -up); o = GiraY(o, turn + R.w); float3 f = normalize(-o), r = normalize(cross(float3(0, 1, 0), f)), u = cross(f, r), d = normalize(f * 1.6 + r * q.x - u * q.y); float t = 0, h = 1; [loop] for (int i = 0; i < 90; i++) { h = Hasta(o + d * t, q, uv); if (h < .0012 * (1 + t) || t > 24) break; t += clamp(h * .85, .002, 1.5); }
    float3 sky = Cielo(d, back); if (t > 24 || h > .02) return sky; float3 p = o + d * t; float2 e = float2(.0015 * (1 + t * .3), 0); float3 n = normalize(float3(Hasta(p + e.xyy, q, uv) - Hasta(p - e.xyy, q, uv), Hasta(p + e.yxy, q, uv) - Hasta(p - e.yxy, q, uv), Hasta(p + e.yyx, q, uv) - Hasta(p - e.yyx, q, uv)));
    float3 s = normalize(float3(-.5, .7, -.45)); float sh = 1, k = .03; [loop] for (int j = 0; j < 22; j++) { float w = Hasta(p + n * .004 + s * k, q, uv); sh = min(sh, 10 * w / k); k += clamp(w, .03, .3); if (sh < .01 || k > 5) break; } sh = saturate(sh); float ao = 1; [loop] for (int a = 1; a <= 4; a++) { float g = a * .09; ao -= max(0, g - Hasta(p + n * g, q, uv)) * 1.1 / a; } ao = saturate(ao);
    float df = saturate(dot(n, s)) * sh, fr = pow(1 - saturate(dot(n, -d)), 5); float3 rf = reflect(d, n), c = col * (df * float3(1.9, 1.75, 1.5) + Cielo(n, back) * .75 * ao + .05); c += pow(saturate(dot(rf, s)), 60) * sh * 1.2 + Cielo(rf, back) * (.06 + .7 * fr) * ao; c = lerp(sky, c, exp(-t * t * .004)); return c / (1 + max(c.r, max(c.g, c.b)) * .22);
}
#endif
float4 main(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
    float2 q = (uv - G.zw) * float2(S.x * S.w, 1); q = float2(q.x * G.x + q.y * G.y, q.y * G.x - q.x * G.y) * G2.w; float4 was = G2.z > .5 ? Ahora.SampleLevel(Muestra, uv, 0) : 0; float3 color = G2.z > .5 ? was.rgb / max(was.a, 1e-4) : 0; float alfa = G2.z > .5 ? was.a : 1;
//@cuerpo
    color = color != color ? 0 : saturate(color); alfa = saturate(alfa) * G2.x; color += (Azar(pos.xy + frac(E.x) * 61) - .5) / 255; return float4(saturate(color) * alfa, alfa * G2.y);
}

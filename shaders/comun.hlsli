cbuffer Datos : register(b0) {
    float4 T;          // x tiempo (s), y proporción, zw tamaño en píxeles
    float4 UV;         // imagen: escala xy, desplazamiento zw
    float4 LIM;        // imagen: coordenada máxima xy, tamaño de textura zw
    float4 CR, CG, CB; // color: cada fila da un canal a partir del color leído (YUV o RGB); w se suma
    float4 A;          // música: x graves, y medios, z agudos, w conjunto; todo a 0 si no suena nada
    float4 M;          // ratón: xy posición de -1 a 1, z presencia; w tono de las barras
    float4 O;          // barras de música: x estilo, y opacidad, z línea de base en píxeles, w altura
    float4 B[16];      // 64 bandas, de graves a agudos, de 0 a 1
};
struct P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
float  h1(float n)  { return frac(sin(n) * 43758.5453); }
float  h2(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float  Banda(float k) { k = clamp(k, 0, 63); uint i = (uint)k, j = min(i + 1, 63); return lerp(B[i / 4][i % 4], B[j / 4][j % 4], frac(k)); }
float3 Color(float3 c) { return float3(dot(CR.xyz, c) + CR.w, dot(CG.xyz, c) + CG.w, dot(CB.xyz, c) + CB.w); }
float3 Luz(float3 c)   { return max(0, float3(dot(CR.xyz, c), dot(CG.xyz, c), dot(CB.xyz, c))); }      // para lo que se suma encima
// Ruido de menos de un nivel de color: evita bandas en los degradados oscuros.
float3 ruido(float3 c, float2 px) { return c + (h2(px + frac(T.x) * 61.0) - .5) / 255.0; }
float3 dither(float3 c, float2 px) { return ruido(Color(c), px); }
// Triángulo que envuelve un círculo de radio 1: un vértice menos por punto que un cuadrado y sin instancias.
static const float2 TRI[3] = {{0, 2}, {-1.7320508, -1}, {1.7320508, -1}};

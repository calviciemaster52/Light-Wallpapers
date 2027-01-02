#include "capa.hlsli"
// Las figuras que dibuja un guion: cada una es un cuadrado a su medida y el borde lo redondea figuras_ps. Tres datos por figura.
Buffer<float4> Datos_ : register(t1);
struct F { float4 pos : SV_Position; float2 p : TEXCOORD0; nointerpolation float4 s : TEXCOORD1; nointerpolation float4 c : COLOR0; nointerpolation float2 k : TEXCOORD2; };
static const float2 C6[6] = {{-1,-1},{1,-1},{-1,1},{-1,1},{1,-1},{1,1}};
F main(uint id : SV_VertexID) {
    uint n = id / 6 * 3; float4 a = Datos_.Load(n), b = Datos_.Load(n + 1), c = Datos_.Load(n + 2); uint kind = (uint)a.x; float2 at = a.yz * Cv.zw, h; float2 q = C6[id % 6]; float s = sin(b.z), co = cos(b.z); F f; float size = b.x * Cv.w, soft = b.y;
    if (kind == 1) { float2 to = float2(a.w, b.w) * Cv.zw, d = to - at; float l = length(d); d = l > 1e-4 ? d / l : float2(1, 0); at = (at + to) / 2; co = d.x; s = d.y; h = float2(l / 2 + size, size); f.s = float4(l / 2, 0, size, 0); }
    else if (kind == 2) { h = float2(a.w * Cv.z, b.w * Cv.w) / 2; f.s = float4(h, saturate(b.x) * min(h.x, h.y), 0); } else if (kind == 3) { h = a.w * Cv.w + size; f.s = float4(a.w * Cv.w, 0, size, 0); } else { h = size; f.s = float4(size, 0, size, soft); }
    h += 1.5; float2 v = q * h; f.p = v; v = float2(v.x * co - v.y * s, v.x * s + v.y * co); f.pos = float4((Cv.xy + at + v) / T.zw * float2(2, -2) + float2(-1, 1), 0, 1); f.c = float4(c.rgb, c.a * R1.x); f.k = float2(kind, 0); return f;
}

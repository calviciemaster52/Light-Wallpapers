#include "comun.hlsli"
// Esfera de 5.200 puntos que respira sola y late con la música. Se gira un poco hacia el ratón.
struct V { float4 pos : SV_Position; float2 q : TEXCOORD0; float3 col : COLOR0; };
V main(uint id : SV_VertexID) {
    float n = id / 3, y = 1 - 2 * (n + .5) / 5200, r = sqrt(1 - y * y), a = n * 2.3999632, t = T.x * .5;
    float3 p = float3(cos(a) * r, y, sin(a) * r);
    float onda = sin(p.x * 3.1 + t) * sin(p.y * 2.7 - t * 1.3) * sin(p.z * 3.4 + t * .8), son = Banda(abs(y) * 60);
    p *= 1 + onda * .16 + son * .34 + A.x * .07;
    float g = T.x * .11 + M.x * M.z * .5, s = sin(g), c = cos(g); p.xz = float2(p.x * c - p.z * s, p.x * s + p.z * c);
    g = .32 - M.y * M.z * .3; s = sin(g); c = cos(g); p.yz = float2(p.y * c - p.z * s, p.y * s + p.z * c);
    float z = 3.3 - p.z, f = 1.95, cerca = saturate(p.z * .5 + .5); V o; o.q = TRI[id % 3];
    o.pos = float4(p.x * f / z / T.y, p.y * f / z, 0, 1); o.pos.xy += o.q * (.0062 / z * (1 + cerca) + .0012 + son * .0016) * float2(1 / T.y, 1);
    float3 col = lerp(float3(.12, .26, .95), float3(.86, .38, .98), saturate(p.y * .45 + .5 + onda)); col = lerp(col, float3(.62, .95, 1), saturate(son * 1.1 + max(onda, 0) * .7));
    o.col = col * (.16 + 1.5 * cerca * cerca) * (1 + son * 1.3); return o;
}

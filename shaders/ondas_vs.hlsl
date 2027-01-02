#include "comun.hlsli"
// Mar de puntos en 3D real: 240 x 110 puntos calculados en la gráfica, sin memoria de vértices.
struct V { float4 pos : SV_Position; float2 q : TEXCOORD0; float3 col : COLOR0; };
V main(uint id : SV_VertexID) {
    uint n = id / 3; id %= 3;
    float t = T.x * .42;
    float u = (n % 240) / 239.0 - .5, v = (n / 240) / 109.0;
    float z = .85 + v * v * 20 + v * 5.5;
    float x = u * (z * 2.5 + 3);
    float h = sin(x * .55 + t) * .42 + sin(z * .62 - t * 1.25 + x * .22) * .38 + sin(x * 1.45 - z * .8 + t * 1.7) * .13;
    float son = Banda(abs(u) * 96) * exp(-z * .10); h += son * .62;      // la música levanta el mar: graves en el centro
    float sway = sin(T.x * .06) * .5;
    float3 p = float3(x + sway, h - 1.55, z);
    float cr = cos(.05), sr = sin(.05);
    p.yz = float2(p.y * cr - p.z * sr * -1.0, p.y * -sr + p.z * cr);
    float f = 1.5;
    V o;
    float px = (.0135 * f / p.z + .0011);
    o.q = TRI[id];
    o.pos = float4(p.x * f / T.y / p.z, p.y * f / p.z, 0, 1);
    float2 cerca = (o.pos.xy - M.xy) * float2(T.y, 1); float g = exp(-dot(cerca, cerca) * 14) * M.z;
    o.pos.y += g * .035 * sin(length(cerca) * 22 - T.x * 5);
    o.pos.xy += o.q * px * float2(1 / T.y, 1);
    float crest = saturate(h * .62 + .5);
    float3 col = lerp(float3(.05, .14, .46), float3(.46, .68, 1.0), crest * crest);
    float fade = exp(-p.z * .085) * smoothstep(.6, 2.2, p.z);
    o.col = col * fade * (.55 + 1.65 * crest + 1.5 * g + son);
    return o;
}

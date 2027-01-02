#include "comun.hlsli"
struct V { float4 pos : SV_Position; float2 q : TEXCOORD0; float3 col : COLOR0; };
V main(uint id : SV_VertexID) {
    uint n = id / 3; id %= 3;
    float3 r = float3(h1(n * 1.17 + .3), h1(n * 2.31 + 7.1), h1(n * 3.73 + 1.9));
    float z = frac(r.z - T.x * .0055) * 9 + .35;
    float2 p = (r.xy - .5) * float2(20, 12);
    float a = T.x * .006, s = sin(a), c = cos(a);
    p = float2(p.x * c - p.y * s, p.x * s + p.y * c);
    float big = pow(h1(n * 5.19 + 3.3), 14);
    V o; o.q = TRI[id];
    float sz = (.0042 + big * .016) / z + .0013 + big * .003;
    o.pos = float4((p.x - M.x * M.z * .22) / z / T.y, (p.y - M.y * M.z * .16) / z, 0, 1);
    o.pos.xy += o.q * sz * float2(1 / T.y, 1);
    float fade = smoothstep(9.3, 6, z) * smoothstep(.35, 1.1, z);
    float tw = .8 + .2 * sin(T.x * (.6 + r.x * 1.4) + r.y * 40);
    float3 col = lerp(float3(1, .72, .52), float3(.62, .80, 1), h1(n * 7.7));
    o.col = col * fade * tw * (.35 + r.x * .65 + big) * (1 + A.x * 1.6 + Banda(r.y * 63) * 1.4);
    return o;
}

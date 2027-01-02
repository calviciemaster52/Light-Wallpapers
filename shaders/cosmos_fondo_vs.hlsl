#include "comun.hlsli"
// El vaivén de la galaxia se calcula tres veces por imagen, no una por píxel.
P main(uint id : SV_VertexID) {
    float2 uv = float2((id << 1) & 2, id & 2); P o; o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
    float a = sin(T.x * .021) * .022, s = sin(a), c = cos(a); float2 p = (uv - .5) * float2(T.y, 1) * .945;
    p = float2(p.x * c - p.y * s, p.x * s + p.y * c) + float2(sin(T.x * .013), cos(T.x * .017)) * .006 + float2(M.x, -M.y) * M.z * .008;
    o.uv = p / float2(T.y, 1) + .5; return o;
}

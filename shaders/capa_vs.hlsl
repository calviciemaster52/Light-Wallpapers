#include "capa.hlsli"
// Un rectángulo girado y, si se inclina, visto en perspectiva. Im.xy a -1 lo voltea.
V main(uint id : SV_VertexID) {
    V o; o.uv = float2(id & 1, id >> 1); o.px = (o.uv * 2 - 1) * R0.zw; float3 p = float3(o.px, 0); float s, c;
    sincos(E5.z, s, c); p = float3(p.x, p.y * c - p.z * s, p.y * s + p.z * c); sincos(E5.w, s, c); p = float3(p.x * c + p.z * s, p.y, p.z * c - p.x * s);
    float w = max(.05, 1 + p.z / (Cv.w * 1.4)); p.xy = float2(p.x * R1.x - p.y * R1.y, p.x * R1.y + p.y * R1.x);
    float2 q = R0.xy / T.zw * float2(2, -2) + float2(-1, 1); o.pos = float4(q * w + p.xy / T.zw * float2(2, -2), 0, w);
    if (Im.x < 0) o.uv.x = 1 - o.uv.x; if (Im.y < 0) o.uv.y = 1 - o.uv.y; return o;
}

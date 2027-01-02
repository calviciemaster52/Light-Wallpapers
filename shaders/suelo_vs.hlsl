#include "mundo.hlsli"
struct G { float4 pos : SV_Position; float3 p : TEXCOORD0; };
G main(uint id : SV_VertexID) { float2 q = float2(id & 1, id >> 1) * 2 - 1; G g; g.p = float3(Ojo.x * .5 + q.x * 90, Mas.x, Ojo.z * .5 + q.y * 90); float4 w = float4(g.p, 1); g.pos = float4(dot(V0, w), dot(V1, w), dot(V2, w), dot(V3, w)); return g; }

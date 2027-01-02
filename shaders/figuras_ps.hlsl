#include "capa.hlsli"
struct F { float4 pos : SV_Position; float2 p : TEXCOORD0; nointerpolation float4 s : TEXCOORD1; nointerpolation float4 c : COLOR0; nointerpolation float2 k : TEXCOORD2; };
float4 main(F i) : SV_Target {
    uint k = (uint)i.k.x; float d, a; float2 p = i.p;
    if (k == 0) { d = length(p); a = saturate(i.s.x - d + .5); if (i.s.w > 0) a = lerp(a, pow(saturate(1 - d / max(i.s.x, .5)), 1.6), saturate(i.s.w)); }
    else if (k == 1) { d = length(float2(max(abs(p.x) - i.s.x, 0), p.y)) - i.s.z; a = saturate(.5 - d); } else if (k == 2) { float2 q = abs(p) - i.s.xy + i.s.z; d = length(max(q, 0)) + min(max(q.x, q.y), 0) - i.s.z; a = saturate(.5 - d); }
    else if (k == 3) { d = abs(length(p) - i.s.x) - i.s.z; a = saturate(.5 - d); } else { float r = i.s.x; p.y += r * .25; d = max(abs(p.x) * .8660254 + p.y * .5, -p.y) - r * .5; p = i.p; a = saturate(.5 - max(abs(p.x) * .8660254 + p.y * .5 - r * .5, -p.y - r * .5)); }
    a *= i.c.a; if (a < .002) discard; return float4(i.c.rgb * a, a * R1.w);
}

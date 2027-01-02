#include "capa.hlsli"
struct F { float4 pos : SV_Position; float2 q : TEXCOORD0; float4 col : COLOR0; nointerpolation float2 h : TEXCOORD1; };
float4 main(F i) : SV_Target {
    float r = length(i.q), a; uint s = (uint)i.h.x;
    if (s == 0) a = smoothstep(1, .15, r); else if (s == 1) a = (1 - abs(i.q.x)) * saturate(1 - i.q.y * i.q.y) * (.5 + .5 * i.q.y); else if (s == 4) a = smoothstep(1, .86, length(i.q + float2(0, .25 * i.q.x * i.q.x)));
    else if (s == 6) a = smoothstep(.62, .92, r) * smoothstep(1, .93, r) * .8 + .10 * (r < .95) + smoothstep(.26, .06, length(i.q - float2(-.36, -.40))) * .8; else { a = saturate(1 - r * r); a = a * a * (s == 5 ? 1 : .75 + .6 * a); }
    a = saturate(a * i.col.a); float3 c = s == 4 ? i.col.rgb * (.78 + .22 * i.q.y) : i.col.rgb; return float4(c * a, a * (1 - i.h.y) * R1.w);
}

#include "comun.hlsli"
float4 main(P i) : SV_Target {
    float2 u = (i.uv - .5) * float2(T.y, 1); float d = dot(u, u);
    float3 c = lerp(float3(.007, .009, .028), float3(.013, .012, .040), i.uv.y);
    c += float3(.07, .10, .36) * exp(-d * 7) * (.55 + .06 * sin(T.x * .4) + A.x * .9) + float3(.16, .05, .24) * exp(-dot(u - float2(.42, -.2), u - float2(.42, -.2)) * 5) * .35;
    return float4(dither(c, i.pos.xy), 1);
}

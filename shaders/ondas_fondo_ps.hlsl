#include "comun.hlsli"
float4 main(P i) : SV_Target {
    float2 u = i.uv;
    float hz = 1 / (1 + pow((u.y - .42) * 6, 2));
    float side = .55 + .45 * sin(u.x * 2.6 + .5 + sin(T.x * .05) * .6);
    float3 c = lerp(float3(.006, .009, .026), float3(.010, .018, .058), u.y);
    c += float3(.10, .20, .62) * hz * side * .42;
    c += float3(.12, .09, .34) * hz * (1.1 - side) * .50;
    return float4(dither(c, i.pos.xy), 1);
}

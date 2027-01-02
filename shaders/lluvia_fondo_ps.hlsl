#include "comun.hlsli"
float4 main(P i) : SV_Target {
    float y = 1 - i.uv.y * 2, h = exp(-abs(y + .36) * 3.2);
    float3 c = lerp(float3(.007, .011, .024), float3(.012, .018, .042), saturate(y * .5 + .5));
    c += float3(.16, .13, .22) * h * (.62 + .18 * sin(i.uv.x * 5 + 1) + .3 * A.x);
    if (y < -.40) c *= .80 + .14 * sin(i.uv.x * 90 + sin(y * 160 + T.x * 1.2) * 1.2);      // suelo mojado
    return float4(dither(c, i.pos.xy), 1);
}

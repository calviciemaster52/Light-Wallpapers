#include "comun.hlsli"
// Lluvia de noche: luces de ciudad desenfocadas, su reflejo en el suelo mojado y 1.500 gotas.
struct V { float4 pos : SV_Position; float2 q : TEXCOORD0; float3 col : COLOR0; };
V main(uint id : SV_VertexID) {
    uint n = id / 3; V o; o.q = TRI[id % 3]; float2 c, e;
    if (n < 88) {
        uint k = n % 44; float a = h1(k * 1.37 + .2), b = h1(k * 2.91 + 4.1), d = h1(k * 5.53 + 2.7); bool abajo = n >= 44;
        float R = .045 + .085 * d * d, x = (a * 2 - 1) * 1.06 - M.x * M.z * .02 * (1 + d), y = -.30 + b * b * .95 + R * .4;
        float brillo = (.75 + .25 * sin(T.x * (.3 + d) + a * 40)) * (.24 + .40 * h1(k * 7.7)) * (1 + Banda(b * 50) * 1.8);
        float3 t = d < .38 ? float3(1, .52, .20) : d < .62 ? float3(1, .24, .34) : d < .84 ? float3(.26, .58, 1) : float3(.30, .95, .82);
        if (abajo) { x += .006 * sin(T.x * 1.7 + y * 30 + a * 9); c = float2(x, -.40 - (y + .40) * .55); e = float2(R * .75, R * 3.4); brillo *= .42; }
        else { c = float2(x, y); e = R; }
        o.col = t * brillo;
    } else {
        float k = n, z = .35 + h1(k * 3.17) * .65, v = 2.1 + 1.5 * z, x = h1(k * 1.71) * 2.3 - 1.15, y = 1.15 - frac(h1(k * 2.33) + T.x * v / 2.5) * 2.5;
        x += (y + 1) * .045 - M.x * M.z * .03 * z; c = float2(x, y); e = float2(.0011 + .0009 * z, .030 + .050 * z);
        o.col = float3(.50, .62, .82) * z * z * (.34 + .40 * A.z);
    }
    o.pos = float4(c, 0, 1); o.pos.xy += o.q * e * float2(1 / T.y, 1); return o;
}

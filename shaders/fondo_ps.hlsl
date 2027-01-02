#include "capa.hlsli"
// Una imagen de fondo con zonas vivas: cada una mueve solo su trozo, con los bordes suaves.
Texture2D<float4> I : register(t0); SamplerState S : register(s0);
float4 main(P i) : SV_Target {
    float2 q = Lienzo(i.uv), d = 0, f = 0; float g = 1;
    [loop] for (uint k = 0; k < (uint)N.x; k++) {
        float4 a = Z[k * 3], b = Z[k * 3 + 1], c = Z[k * 3 + 2]; float2 e = (q - a.xy) * float2(1.777778, 1), n = float2(dot(e, b.xy), dot(e, float2(-b.y, b.x))) / a.zw; float m = smoothstep(1, .2, dot(n, n));
        [branch] if (m > 0) {
            float s = T.x * c.x, F = b.w * m * (1 + 1.5 * c.y * A.x);
            if (b.z < .5) d += F * .0050 * float2(sin(e.y * 70 + s * 2.1) + .6 * sin(e.y * 41 - s * 1.3 + e.x * 20), .7 * sin(e.x * 46 + s * 1.7) + .5 * sin(e.y * 90 - s * 2.6));
            else if (b.z < 1.5) d += F * .020 * b.xy * (sin(s * 1.1 + n.y * 1.2) + .35 * sin(s * 2.3 + n.x * 2));
            else if (b.z < 2.5) d += F * .0030 * float2(sin(e.y * 160 - s * 6) + sin(e.y * 97 - s * 4.1 + e.x * 40), .5 * sin(e.x * 120 + s * 3));
            else if (b.z < 3.5) d -= e * F * .07 * (.5 + .5 * sin(s * 1.3));
            else if (b.z < 4.5) g += F * .8 * (.5 + .5 * sin(s * 1.6)) * (.85 + .15 * sin(s * 7.3));
            else f += F * .10 * b.xy;
        }
    }
    float2 h = float2(.5625, 1); float2 uv = (q + d * h) * Im.xy + Im.zw; float3 c;
    // Corriente: la imagen avanza sin fin alternando dos copias desfasadas que se van relevando.
    [branch] if (dot(f, f) > 0) { float p = frac(T.x * N.y * .14); f *= h * Im.xy; c = lerp(I.SampleLevel(S, uv - f * (p - .5), 0).rgb, I.SampleLevel(S, uv - f * (frac(p + .5) - .5), 0).rgb, abs(p * 2 - 1)); }
    else c = I.SampleLevel(S, uv, 0).rgb;
    return float4(saturate(Color(c) * g), 1);
}

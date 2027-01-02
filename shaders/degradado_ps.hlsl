#include "capa.hlsli"
// Fondo de color: 0 en línea, 1 desde el centro, 2 seda en movimiento.
float4 main(P i) : SV_Target {
    float2 q = (Lienzo(i.uv) - .5) * float2(1.777778, 1); float t = T.x * Q.z, k;
    if (Q.x < .5) k = dot(q, R1.xy) + .5 + .12 * Q.y * sin(t * .4);
    else if (Q.x < 1.5) k = length(q - .25 * Q.y * float2(sin(t * .23), cos(t * .31))) * 1.1;
    else { float2 w = q * 1.6 + .6 * Q.y * float2(sin(t * .21 + q.y * 2.4), cos(t * .17 + q.x * 2.1)); w += .35 * Q.y * float2(sin(w.y * 3.1 + t * .33), sin(w.x * 2.7 - t * .27)); k = .5 + .5 * sin(w.x * 1.7 + w.y * 2.3 + t * .15); k = k * k * (3 - 2 * k); }
    return float4(saturate(ruido(lerp(Tin.rgb, Tin2.rgb, saturate(k)) * (1 + .35 * Tin2.w * A.x), i.pos.xy)), 1);
}

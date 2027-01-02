#include "mundo.hlsli"
// El cielo de un mundo 3D. Con suelo, lo de debajo del horizonte es su reflejo: el suelo se dibuja encima y deja ver lo que le toque.
float4 main(P i) : SV_Target {
#ifdef AMPLIA
    return float4(ruido(Foto.SampleLevel(S, i.uv, 0).rgb, i.pos.xy), 1);      // un cielo con nubes se calcula a la mitad y se amplía: es suave y no se distingue
#endif
    float2 q = float2(i.uv.x * 2 - 1, 1 - i.uv.y * 2); float3 d = normalize(RX.xyz * q.x + RY.xyz * q.y + RZ.xyz); if (Piso.w > 0 && d.y < 0) { d.y = -d.y; if (Piso.w == 5) d.y = abs(d.y + (n3(float3(d.xz / max(d.y, .02) * 3, Ojo.w)) - .5) * .05); }
    return float4(ruido(Ver(Cielo(d, -1)), i.pos.xy), 1);
}

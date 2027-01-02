#include "capa.hlsli"
Texture2D<float4> I : register(t0); SamplerState S : register(s0);
// Imágenes y letras. En las letras (Im.z = 1) el color va de arriba abajo entre dos tonos y puede llevar borde.
float4 main(V i) : SV_Target {
    float4 c = I.Sample(S, i.uv); [branch] if (Im.z > .5) {
        float a = c.a; float3 t = lerp(Tin.rgb, Tin2.rgb, smoothstep(.2, .8, i.uv.y)); t = Color(t); float m = 0; [branch] if (E0.z > 0) { [loop] for (int k = 0; k < 20; k++) { float s, o; sincos(k * .314159, s, o); m = max(m, I.SampleLevel(S, i.uv + float2(o * E0.z, s * E0.w), 0).a); } }
        float f = max(a, m); c = float4(lerp(E4.rgb, t, f > 0 ? a / f : 1) * f, f);
    } else c.rgb = saturate(float3(dot(CR.xyz, c.rgb), dot(CG.xyz, c.rgb), dot(CB.xyz, c.rgb)) + float3(CR.w, CG.w, CB.w) * c.a) * Tin.rgb;
    float2 d = abs(i.px) - R0.zw + R1.z; float a = saturate(.5 - (length(max(d, 0)) + min(max(d.x, d.y), 0) - R1.z) / max(fwidth(i.px.x), .5)) * Tin.a;
    return float4(c.rgb * a, c.a * a * R1.w);
}

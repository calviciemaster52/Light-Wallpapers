#include "comun.hlsli"
// Barras de música sobre cualquier fondo: 1 abajo, 2 en el centro hacia los dos lados, 3 en círculo.
struct V { float4 pos : SV_Position; float2 q : TEXCOORD0; nointerpolation float2 h : TEXCOORD1; float4 col : COLOR0; };
static const float2 K[6] = {{-1,-1},{1,-1},{-1,1},{-1,1},{1,-1},{1,1}};
float3 Tono(float k) { return .5 + .5 * cos(6.28318 * (k + float3(0, .33, .67))); }
V main(uint id : SV_VertexID) {
    float n = id / 6, w, v; float2 c, ex = float2(1, 0), k = K[id % 6]; V o;
    if (O.x < 2.5) {
        float d = abs(n - 31.5), paso = T.z * .56 / 64; v = Banda(d * 2 - 1); w = paso * .29;
        float a = v * O.w * T.w; c = float2(T.z * .5 + (n - 31.5) * paso, O.x < 1.5 ? O.z - w - a * .5 : T.w * .5); o.h = float2(w, w + a * .5);
    } else {
        float a = n / 96 * 6.28318, R = T.w * (.19 + .012 * A.x); v = Banda(abs(n - 48) * 1.3); w = R * .0185; ex = float2(cos(a), sin(a));
        float l = v * O.w * T.w * .8; c = T.zw * .5 + float2(sin(a), -cos(a)) * (R + l * .5); o.h = float2(w, w + l * .5);
    }
    o.q = k * (o.h + 1); float2 p = c + ex * o.q.x + float2(-ex.y, ex.x) * o.q.y;
    o.pos = float4(p / T.zw * float2(2, -2) + float2(-1, 1), 0, 1);
    float3 t = M.w > 2.5 ? UV.rgb : M.w < .5 ? float3(1, 1, 1) : M.w < 1.5 ? lerp(float3(.36, .55, 1), float3(.80, .52, 1), v) : Tono(n / 96 + T.x * .02);
    o.col = float4(t, O.y * (.55 + .4 * v)); return o;
}

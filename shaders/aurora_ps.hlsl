#include "comun.hlsli"
float ns(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(h2(i), h2(i + float2(1, 0)), f.x), lerp(h2(i + float2(0, 1)), h2(i + 1), f.x), f.y); }
float4 main(P i) : SV_Target {
    float2 u = float2((i.uv.x - .5) * T.y + M.x * M.z * .03, 1 - i.uv.y);
    float t = T.x * .055;
    float3 c = lerp(float3(.010, .050, .080), float3(.008, .014, .062), u.y);
    float son = Banda(abs(i.uv.x - .5) * 110);
    [unroll] for (int k = 0; k < 3; k++) {
        float q = k * 1.7;
        float bend = ns(float2(u.x * 1.1 + q * 3 + t * .7, t + q)) + .5 * ns(float2(u.x * 2.7 - t * 1.1 + q, q * 5 + t * .6));
        float base = .30 + .13 * k + (bend - .75) * .34;
        float d = u.y - base;
        float ray = .55 + .45 * ns(float2(u.x * 16 + bend * 7 + q * 9, t * 3.2 + q));
        float g = smoothstep(-.035, .03, d) * exp(-max(d, 0) * (4.6 + k * 1.2)) * ray;
        float3 col = lerp(float3(.08, .95, .58), float3(.16, .24, .95), saturate(d * 2.3 + k * .14));
        c += col * g * (.86 - .17 * k) * (1 + son * 1.1 + A.x * .5);
    }
    c += float3(.05, .20, .17) * exp(-abs(u.y - .30) * 5) * .35;
    float2 sp = i.pos.xy; float st = h2(floor(sp / 2));
    c += step(.9988, st) * (st - .9988) * 450 * smoothstep(.35, .8, u.y);
    float ridge = .11 + .055 * ns(float2(u.x * 2.2 + 3, 1)) + .022 * ns(float2(u.x * 8, 4)) + .006 * ns(float2(u.x * 34, 9));
    c = lerp(float3(.004, .009, .014), c, smoothstep(ridge - .002, ridge + .003, u.y));
    return float4(dither(c, sp), 1);
}

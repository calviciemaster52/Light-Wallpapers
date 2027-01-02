#include "solido.hlsli"
// Superficie: color, dibujo, metal, rugosidad, cristal y brillo propio, con la luz del sol, sus sombras y el reflejo del cielo.
float2 Cara(float3 p) { float3 a = abs(p); return a.y > max(a.x, a.z) ? p.xz : a.x > a.z ? p.zy : p.xy; }      // de qué lado de la figura cae el punto
float2 Dibujo(float3 p, inout float3 c, inout float rough, inout float metal) {      // superficies que se calculan solas. Devuelve la altura y la oclusión
    int k = (int)Piel.x; p *= Piel.y; [branch] if (k == 0) return float2(0, 1); float3 d = c;
    [branch] if (k == 1) { float r = length(p.xz + f3(p * float3(2, .5, 2)) * .25) * 9, g = frac(r), v = smoothstep(0, .7, g) * smoothstep(1, .8, g), h = n3(p * float3(60, 3, 60)); c = lerp(d, d * .42, v * .7 + h * .25); rough = saturate(rough + .15 * h); return float2(h * .25 - v * .3, 1); }      // madera
    [branch] if (k == 2) { float a = f3(p * 3), v = pow(1 - abs(sin((p.x + p.y * .6) * 5 + a * 11)), 5); c = lerp(d, Otro.rgb * .35, v * .8) * (.85 + .3 * a); return float2(0, 1); }      // mármol
    [branch] if (k == 3) { float3 q = p * 4; float row; float2 f2 = Cara(q) * float2(1, 2); row = floor(f2.y); float2 t = float2(f2.x + .5 * fmod(abs(row), 2), f2.y); float2 u = abs(frac(t) - .5) * 2; float j = max(smoothstep(.86, .96, u.x), smoothstep(.78, .92, u.y)); float r = h2(floor(t)); c = lerp(d * (.7 + .5 * r), .35, j); rough = lerp(rough, 1, .6); return float2(-j + n3(p * 40) * .2, 1 - j * .35); }      // ladrillo
    [branch] if (k == 4) { float3 q = floor(p * 4 + .5); c = fmod(abs(q.x + q.y + q.z), 2) < .5 ? d : Otro.rgb; return float2(0, 1); }      // tablero
    [branch] if (k == 5) { float s = frac(p.y * 6 + p.x * 3); c = lerp(d, Otro.rgb, smoothstep(.48, .52, s) * smoothstep(1, .96, s)); return float2(0, 1); }      // rayas
    [branch] if (k == 6) { float a = f3(p * 4 + 3), o = smoothstep(.45, .62, a); c = lerp(d, float3(.22, .07, .025) * (.5 + a), o); rough = lerp(rough, .95, o); metal = lerp(metal, 0, o); return float2(o * n3(p * 50) * .5, 1); }      // óxido
    [branch] if (k == 7) { float a = f3(p * 2.1 + 5) * .75 + f3(p * 7) * .25, l = smoothstep(.50, .53, a), ice = smoothstep(.36, .42, abs(p.y) / max(Piel.y, .01) + (a - .5) * .25); c = lerp(d * (.6 + a), Otro.rgb * (.5 + a), l); c = lerp(c, .85, ice); rough = lerp(.25, .9, max(l, ice)); return float2(l * a * .8, 1); }      // planeta
    [branch] if (k == 8) { float a = f3(p * 5), r = pow(1 - abs(a * 2 - 1), 7); c = d * .06; return float2(a * .6, 1 + r * 30); }      // lava: la oclusión por encima de 1 es brillo
    float2 h = Cara(p * 6) + .5; float2 t = abs(frac(h) - .5) * 2; float e = smoothstep(.80, .9, max(t.x, t.y)); c = lerp(d, d * .25, e); return float2(-e * .6, 1 - e * .3);      // placas
}
float4 main(F i) : SV_Target {
    if (Vivo.w > .5) clip(i.k.y); float3 eye = Ojo.xyz; if (Vivo.w > .5) eye.y = 2 * Mas.x - eye.y; float3 n = normalize(i.n), v = normalize(eye - i.p), c = i.c.rgb, g0 = cross(ddx(i.p), ddy(i.p)); if (dot(n, g0) * dot(g0, v) < 0) n = -n; float metal = Mate.x, rough = Mate.y; if (i.m.x >= 0) { metal = max(metal, i.m.x); rough = clamp(i.m.y * Mate.y * 2.5, .03, 1); }      // un modelo conserva su material; el mando de pulido lo sube o lo baja
   
    [branch] if (Mate.w > .5 && i.uv.x > -8) { float4 t = Foto.Sample(SR, i.uv); c *= Lin(t.rgb / max(t.a, .01)); if (t.a < .35) discard; } float2 b = Dibujo(i.o, c, rough, metal);
    [branch] if (Piel.z > 0) { float3 dx = ddx(i.p), dy = ddy(i.p), r1 = cross(dy, n), r2 = cross(n, dx); float det = dot(dx, r1); float3 g = sign(det) * (ddx(b.x) * r1 + ddy(b.x) * r2) * Piel.z * .02 * saturate(1.4 - fwidth(b.x) * 7); n = normalize(abs(det) * n - g); }
    float glow = b.y > 1 ? b.y - 1 : 0, occ = min(b.y, 1); if (Piso.w > 0 && Vivo.w < .5) occ *= lerp(.55, 1, saturate(i.k.y * 5 + n.y * .5 + .5)); float3 o = Brdf(n, v, saturate(c), metal, rough, i.p, occ); o += i.c.rgb * (Otro.w * Otro.w * 5 * (1 + i.k.x) + i.k.x * .25) + float3(1, .22, .03) * glow * .35;
    float a = i.c.a; [branch] if (Mate.z > 0) { float fr = .04 + .96 * pow(1 - saturate(dot(n, v)), 5), g = Mate.z; float3 in_ = refract(-v, n, .68), back = Entorno(normalize(in_ + reflect(-v, n) * .25 * (1 - abs(dot(n, v)))), rough * .8) * lerp(1, i.c.rgb, .55 + .4 * (1 - saturate(dot(n, v)))), shine = Entorno(reflect(-v, n), rough), h = normalize(v + Sol.xyz); shine += SolC.rgb * Sol.w * pow(saturate(dot(n, h)), 4 / pow(max(rough, .05), 2.2)) * 6; o = lerp(o, back * (1 - fr) + shine * (fr + .05) + i.c.rgb * Otro.w * Otro.w * 4, g); a *= lerp(1, saturate(.62 + fr + dot(shine, .04)), g); }
    o = Niebla(o, i.p); return float4(Ver(o) * a, a);
}

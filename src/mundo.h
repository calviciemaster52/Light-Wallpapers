// Cuentas de un mundo 3D: cámara, luz, sombras y dónde queda cada figura. Sin Windows ni gráfica, para poder probarlas aparte.
// Medidas: 1 es el alto de la pantalla y la pantalla queda en z = 0, así que una figura sin tocar cae justo donde dicen sus mandos de posición.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "creacion.h"
#include "malla.h"
struct MundoC { float V[4][4], S[3][4], Ojo[4], Sol[4], SolC[4], Alto[4], Bajo[4], Piso[4], Mas[4], RX[4], RY[4], RZ[4]; };
struct CosaC { float W[3][4], Tinte[4], Otro[4], Mate[4], Rep[4], Vivo[4], Piel[4]; };
struct Body { int layer = 0; const float* v = nullptr; float x = .5f, y = .5f, s = 1, a = 0, op = 1; float half[3]{.5f, .5f, .5f}; float at[3]{}, reach = 1, near_ = 0; };      // reach: hasta dónde llega desde su centro; near_: lo cerca que está de quien mira
inline float Linear(float c) { return c * (c * (c * .305306f + .682171f) + .0125228f); }
inline void Lit3(float v, float* o) { unsigned c = unsigned(std::clamp(v, 0.f, 16777215.f)); o[0] = Linear((c >> 16 & 255) / 255.f); o[1] = Linear((c >> 8 & 255) / 255.f); o[2] = Linear((c & 255) / 255.f); }
inline bool Is4(int k) { return k >= SO_4CUBE && k <= SO_4CELL24; }
inline int Copies(const float* v) { return v[V_REPS] > .5f ? std::clamp(int(v[V_REPN]), 1, 1000) : 1; }
inline float BodySize(const Body& b) { return .35f * b.v[V_SIZE] * b.s; }
// Hasta dónde llega una repetición, en tamaños de la figura
inline float Spread3(const float* v) {
    float n = float(Copies(v)), g = v[V_GAP] * 1.15f, side = std::ceil(std::sqrt(n)); if (n < 2) return 0; switch (int(v[V_REPS])) { case 1: return (n - 1) * g / 2; case 2: case 3: case 10: return (side - 1) * g * .7072f; case 4: return std::max(g * n / 6.2832f, g * .5f); case 5: return std::hypot(g * 1.6f, (n - 1) * g * .065f); case 6: return g * std::sqrt(n) / 3.3f; case 7: return g * std::cbrt(n) * 1.1f; case 8: return g * n * .13f + g * 2; default: return (std::ceil(std::cbrt(n) - .001f) - 1) * g * .87f; }
}
inline void Settle3(Body& b) {
    auto v = b.v; b.at[0] = (b.x - .5f) * 16 / 9; b.at[1] = .5f - b.y; b.at[2] = v[V_Z]; bool four = Is4(int(v[V_STYLE])); float w = four ? 1 : std::max({v[V_W] * b.half[0], v[V_H] * b.half[1], v[V_LONG] * b.half[2]}) * 1.74f; b.reach = BodySize(b) * (w * (1 + 3 * v[V_BANDS]) + Spread3(v));
}
struct Camera3 { float eye[3], F[3], R[3], U[3], lens; };      // lens: a esta distancia, la pantalla mide 1 de alto
inline Camera3 Look3(const float* w, float time, float mx, float my) {
    Camera3 c; float yaw = (w[V_YAW] + time * w[V_SPIN] * 10 + mx * w[V_DEPTH] * 14) * .0174533f, pitch = std::clamp(w[V_PITCH] + my * w[V_DEPTH] * 7, -89.f, 89.f) * .0174533f; c.lens = .5f / std::tan(std::clamp(w[V_FOV], 5.f, 130.f) * .00872665f); float d = c.lens * w[V_ZOOM], cp = std::cos(pitch), sp = std::sin(pitch), cy = std::cos(yaw), sy = std::sin(yaw);
    float e[3] = {sy * cp * d, sp * d, cy * cp * d}; if (w[V_FLOOR] > .5f) e[1] = std::max(e[1], .5f - w[V_FLOORY] + .02f); float l = std::sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]); for (int k = 0; k < 3; k++) { c.eye[k] = e[k]; c.F[k] = -e[k] / l; } float h = std::hypot(c.F[0], c.F[2]); if (h < 1e-4f) { c.R[0] = cy; c.R[1] = 0; c.R[2] = -sy; } else { c.R[0] = -c.F[2] / h; c.R[1] = 0; c.R[2] = c.F[0] / h; }
    c.U[0] = c.R[1] * c.F[2] - c.R[2] * c.F[1]; c.U[1] = c.R[2] * c.F[0] - c.R[0] * c.F[2]; c.U[2] = c.R[0] * c.F[1] - c.R[1] * c.F[0]; return c;
}
inline float Dot3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
// Todo lo que la gráfica necesita saber del mundo. ch: alto del lienzo de 16:9 en píxeles; W y H: los de la pantalla
inline MundoC World3(const float* w, const Camera3& c, const std::vector<Body>& all, float time, float W, float H, float ch, float shadow) {
    MundoC m{}; float zx = 2 * c.lens * ch / W, zy = 2 * c.lens * ch / H, n = .02f, f = 220, d = -Dot3(c.F, c.eye); auto row = [&](float* o, const float* a, float k, float add) { for (int i = 0; i < 3; i++) o[i] = a[i] * k; o[3] = -Dot3(a, c.eye) * k + add; }; row(m.V[0], c.R, zx, 0); row(m.V[1], c.U, zy, 0); for (int i = 0; i < 3; i++) { m.V[2][i] = c.F[i] * f / (f - n); m.V[3][i] = c.F[i]; } m.V[2][3] = (d - n) * f / (f - n); m.V[3][3] = d;
    for (int i = 0; i < 3; i++) { m.RX[i] = c.R[i] / zx; m.RY[i] = c.U[i] / zy; m.RZ[i] = c.F[i]; m.Ojo[i] = c.eye[i]; } m.Ojo[3] = time; m.RZ[3] = w[V_SPEED];
    float a = w[V_SUNA] * .0174533f, e = std::clamp(w[V_SUNH], 1.f, 90.f) * .0174533f, L[3] = {std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)}; std::copy(L, L + 3, m.Sol); m.Sol[3] = w[V_SUNF]; Lit3(w[V_C3], m.SolC); m.SolC[3] = w[V_AMB]; Lit3(w[V_C1], m.Alto); m.Alto[3] = w[V_STYLE]; Lit3(w[V_C2], m.Bajo); m.Bajo[3] = w[V_FOG]; Lit3(w[V_C4], m.Piso); m.Piso[3] = w[V_FLOOR]; m.Mas[0] = .5f - w[V_FLOORY]; m.Mas[1] = w[V_SHINE];
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}; for (auto& b : all) for (int i = 0; i < 3; i++) { lo[i] = std::min(lo[i], b.at[i] - b.reach); hi[i] = std::max(hi[i], b.at[i] + b.reach); } if (!all.empty() && shadow > 0 && w[V_SUNF] > .01f) {
        float C[3], r = 0; for (int i = 0; i < 3; i++) { C[i] = (lo[i] + hi[i]) / 2; } for (auto& b : all) { float q[3] = {b.at[0] - C[0], b.at[1] - C[1], b.at[2] - C[2]}; r = std::max(r, std::sqrt(Dot3(q, q)) + b.reach); } r = std::clamp(r, .05f, 14.f); float X[3] = {L[2], 0, -L[0]}, k = std::hypot(X[0], X[2]); if (k < 1e-4f) { X[0] = 1; X[2] = 0; } else { X[0] /= k; X[2] /= k; } float Y[3] = {L[1] * X[2] - L[2] * X[1], L[2] * X[0] - L[0] * X[2], L[0] * X[1] - L[1] * X[0]};
        auto put = [&](float* o, const float* q, float s) { for (int i = 0; i < 3; i++) o[i] = q[i] * s; o[3] = .5f - Dot3(q, C) * s; }; put(m.S[0], X, .5f / r); put(m.S[1], Y, -.5f / r); put(m.S[2], L, -1 / (6 * r)); m.Mas[2] = 1 / shadow; m.Mas[3] = 1; }
    return m;
}
inline CosaC Thing3(const Body& b, float time, bool picture, int edges) {
    auto v = b.v; CosaC c{}; float s = BodySize(b), sz = std::sin(-b.a), cz = std::cos(-b.a), ax = v[V_TILTX] * .0174533f, ay = v[V_TILTY] * .0174533f, sx = std::sin(ax), cx = std::cos(ax), sy = std::sin(ay), cy = std::cos(ay); bool four = edges > 0;
    float R[3][3] = {{cz * cy - sz * sx * sy, -sz * cx, cz * sy + sz * sx * cy}, {sz * cy + cz * sx * sy, cz * cx, sz * sy - cz * sx * cy}, {-cx * sy, sx, cx * cy}}, k[3] = {four ? s : s * v[V_W], four ? s : s * v[V_H], four ? s : s * v[V_LONG]}; for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) c.W[i][j] = R[i][j] * k[j]; c.W[i][3] = b.at[i]; }
    Lit3(v[V_C1], c.Tinte); c.Tinte[3] = b.op; Lit3(v[V_C2], c.Otro); c.Otro[3] = v[V_GLOW]; c.Mate[0] = v[V_METAL]; c.Mate[1] = std::max(v[V_ROUGH], .03f); c.Mate[2] = v[V_CLEAR]; c.Mate[3] = picture ? 1.f : 0.f; c.Rep[0] = Copies(v) > 1 ? v[V_REPS] : 0; c.Rep[1] = float(Copies(v)); c.Rep[2] = v[V_GAP]; c.Rep[3] = v[V_VARY]; c.Vivo[0] = four ? 0 : std::fmod(time * v[V_SPIN], 6.2831853f); c.Vivo[1] = std::fmod(time * v[V_ORBIT], 6.2831853f); c.Vivo[2] = v[V_BANDS]; c.Piel[0] = v[V_SKIN]; c.Piel[1] = v[V_SKINS] * 2; c.Piel[2] = v[V_BUMP]; c.Piel[3] = float(edges); return c;
}
// Las aristas de un cuerpo de cuatro dimensiones, girado en planos que no existen en las tres nuestras
inline int Edges4(int kind, float time, float thick, float* to) {
    auto& f = Solid4(kind); float a = time * .7f, b = time * .43f, c = time * .29f; int n = 0; auto turn = [](float& p, float& q, float t) { float s = std::sin(t), k = std::cos(t), x = p * k - q * s; q = p * s + q * k; p = x; }; auto put = [&](int i) { float x = f.at[i * 4], y = f.at[i * 4 + 1], z = f.at[i * 4 + 2], w = f.at[i * 4 + 3]; turn(x, w, a); turn(y, z, b); turn(z, w, c); turn(x, y, b * .5f); float k = .95f / (1.9f - w); *to++ = x * k; *to++ = y * k; *to++ = z * k; *to++ = thick * k; };
    for (auto [p, q] : f.edge) { if (n++ >= 96) break; put(p); put(q); } return std::min<int>((int)f.edge.size(), 96);
}
// Dónde se ve una figura en la pantalla, para elegirla y arrastrarla: centro y media medida, de 0 a 1
inline bool Seen3(const Body& b, const MundoC& m, float* box) {
    float r = b.reach * (Copies(b.v) > 1 ? 1 : .62f), lo[2] = {9, 9}, hi[2] = {-9, -9}; for (int k = 0; k < 8; k++) { float p[3] = {b.at[0] + (k & 1 ? r : -r), b.at[1] + (k & 2 ? r : -r), b.at[2] + (k & 4 ? r : -r)}, w = Dot3(m.V[3], p) + m.V[3][3]; if (w < .05f) return false; float x = (Dot3(m.V[0], p) + m.V[0][3]) / w * .5f + .5f, y = .5f - (Dot3(m.V[1], p) + m.V[1][3]) / w * .5f; lo[0] = std::min(lo[0], x); hi[0] = std::max(hi[0], x); lo[1] = std::min(lo[1], y); hi[1] = std::max(hi[1], y); }
    box[0] = (lo[0] + hi[0]) / 2; box[1] = (lo[1] + hi[1]) / 2; box[2] = (hi[0] - lo[0]) / 2; box[3] = (hi[1] - lo[1]) / 2; return true;
}

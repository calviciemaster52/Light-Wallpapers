// Lo que un fondo de la galería no puede hacerle a nadie: dar un susto con el volumen ni llenar la pantalla de destellos.
// Solo cuentas, sin Windows, para poder probarlas solas (pruebas/filtros). Lo usa importer.cpp al subir y al descargar.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// Cuánto se nota un sonido, como lo mide la norma de la radio y la televisión (ITU-R BS.1770): no es el volumen del archivo, es el que oye una persona.
struct Loud {
    double sum = 0, z[2][2][2]{}; int n = 0; float top = 0; std::vector<float> part;      // part: la energía de cada décima de segundo
    void Feed(const short* q, size_t frames) {      // estéreo a 48.000 Hz
        static const double b[2][3] = {{1.53512485958697, -2.69169618940638, 1.19839281085285}, {1, -2, 1}}, a[2][2] = {{-1.69065929318241, .73248077421585}, {-1.99004745483398, .99007225036621}};
        for (size_t i = 0; i < frames; i++) {
            for (int c = 0; c < 2; c++) { double v = q[i * 2 + c] / 32768.; top = std::max(top, float(std::abs(v))); for (int k = 0; k < 2; k++) { auto& s = z[c][k]; double o = b[k][0] * v + s[0]; s[0] = b[k][1] * v - a[k][0] * o + s[1]; s[1] = b[k][2] * v - a[k][1] * o; v = o; } sum += v * v; }
            if (++n == 4800) { part.push_back(float(sum / n)); sum = 0; n = 0; }
        }
    }
    static double Db(double e) { return e > 1e-12 ? -.691 + 10 * std::log10(e) : -120; }
    double Most() const { double m = 0; for (size_t i = 0; i < part.size(); i++) { double e = 0; int k = 0; for (; k < 4 && i + k < part.size(); k++) e += part[i + k]; m = std::max(m, e / k); } return Db(part.empty() && n ? sum / n : m); }      // el trozo más fuerte: un grito al final no se esconde detrás de un rato callado
    double Whole() const {      // el conjunto, sin contar los silencios
        auto mean = [&](double floor) { double e = 0; int k = 0; for (size_t i = 0; i + 4 <= part.size(); i++) { double w = (part[i] + part[i + 1] + part[i + 2] + part[i + 3]) / 4; if (Db(w) > floor) { e += w; k++; } } return k ? e / k : 0; };
        double first = mean(-70); return first > 0 ? Db(mean(std::max(-70., Db(first) - 10))) : Most();
    }
    float Gain() const { double db = std::min({0., -16 - Whole(), -11 - Most(), top > 0 ? -1.5 - 20 * std::log10(double(top)) : 0.}); return db > -.2 ? 1.f : float(std::pow(10, db / 20)); }      // por cuánto hay que multiplicar. Nunca sube: lo flojo se queda flojo
};

// Destellos que pueden sentar mal (WCAG 2.3.1): más de tres en un segundo en un cuarto de la pantalla.
struct Flash {
    enum { W = 32, H = 18 }; struct Cell { float edge = -1, last = 0; int way = 0, turn = 0, n = 0; double at[8]{}; } cell[W * H]; bool bad = false; int worst = 0;
    void Feed(const float* light, double t) {      // la luz de cada zona, de 0 a 1, y en qué segundo
        int many = 0; for (int i = 0; i < W * H; i++) {
            auto& c = cell[i]; float v = light[i]; if (c.edge < 0) { c.edge = c.last = v; continue; }
            int way = v > c.last ? 1 : v < c.last ? -1 : c.way; if (c.way && way != c.way) c.edge = c.last; c.way = way; c.last = v;      // un cambio se mide desde donde dio la vuelta
            if (way != c.turn && std::abs(v - c.edge) >= .1f && std::min(v, c.edge) < .8f) { c.turn = way; c.at[c.n++ & 7] = t; }
            if (c.n >= 7 && t - c.at[(c.n - 7) & 7] < .999) many++;      // siete cambios son tres destellos y medio
        }
        worst = std::max(worst, many); bad |= many * 4 >= W * H;
    }
};

// Con qué medidas y cuánto detalle cabe un vídeo en lo que se puede subir. Falso: dura demasiado y habría que dejarlo irreconocible.
struct Shape { int w = 0, h = 0; double rate = 0; };      // la pantalla que tiene que llenar, como en Convert, y los bits por segundo
static inline bool FitFilm(double secs, double w, double h, double fps, double bytes, Shape& out) {
    if (secs <= 0 || w < 2 || h < 2) return false; double room = bytes * .88 * 8 / secs; fps = std::clamp(fps, 10., 60.);      // el codificador no acierta justo: se deja sitio
    static const int size[][2] = {{3840, 2160}, {2560, 1440}, {1920, 1080}, {1280, 720}}; for (auto& k : size) { double z = std::min(1., std::max(k[0] / w, k[1] / h)), dots = w * z * h * z * fps; if (room < dots * .035) continue; out = {k[0], k[1], std::min(room, std::max(2e6, dots * .12))}; return true; } return false;
}

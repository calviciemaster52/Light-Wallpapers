// Comprueba src/dentro.h con las muestras de la carpeta «muestras», iguales que las del servidor, y con miles de copias estropeadas: ninguna puede colarse con algo añadido ni hacer que se lea fuera.
// Uso: prueba <carpeta de muestras>; con «--lista», lee «tipo archivo» de la entrada y dice 1 o 0 de cada uno, para compararlo con el servidor.
#include "../../src/dentro.h"
#include <cstdio>
#include <random>
#include <vector>
using Data = std::vector<uint8_t>;
static Data Load(const std::string& f) { Data d; if (FILE* h = fopen(f.c_str(), "rb")) { uint8_t b[65536]; for (size_t n; (n = fread(b, 1, sizeof b, h)) > 0;) d.insert(d.end(), b, b + n); fclose(h); } return d; }
static bool Good(const Data& d, dentro::Kind k, dentro::Made* m = nullptr) { dentro::Made z; auto own = new uint8_t[d.size() ? d.size() : 1]; if (!d.empty()) memcpy(own, d.data(), d.size()); bool ok = dentro::Good(own, d.size(), k, z); delete[] own; if (m) *m = z; return ok; }      // en su propio hueco: si se lee un byte de más, el vigilante de memoria lo dice
int main(int n, char** a) {
    if (n != 2) return 2; if (!strcmp(a[1], "--lista")) { int k; char f[1000]; while (scanf("%d %999s", &k, f) == 2) printf("%d\n", Good(Load(f), dentro::Kind(k))); return 0; } std::string dir = a[1]; int bad = 0; auto is = [&](const char* what, bool ok) { if (!ok) { printf("MAL  %s\n", what); bad++; } };
    struct { const char* file; dentro::Kind kind; } all[] = {{"imagen.jpg", dentro::PICTURE}, {"imagen.png", dentro::PICTURE}, {"video.mp4", dentro::VIDEO}, {"sonido.m4a", dentro::SONG}}; std::mt19937 dice(7);
    for (auto& s : all) {
        auto d = Load(dir + "/" + s.file); if (d.empty()) { printf("falta %s\n", s.file); continue; } dentro::Made m; is(s.file, Good(d, s.kind, &m)); if (s.kind != dentro::SONG) is("con medidas", m.w > 0 && m.h > 0);
        auto x = d; for (int k = 0; k < 64; k++) x.push_back(uint8_t(dice())); is("con algo pegado detrás no vale", !Good(x, s.kind)); x = d; x.pop_back(); is("cortado no vale", !Good(x, s.kind)); x = d; x[0] ^= 1; x[4] ^= 1; is("con otra cabecera no vale", !Good(x, s.kind)); for (int k = 0; k < 4; k++) if (k != s.kind) is("no pasa por otra cosa", !Good(d, dentro::Kind(k)));
        for (int k = 0; k < 4000; k++) { x = d; for (int q = 1 + dice() % 3; q--;) x[dice() % (k & 1 ? x.size() : std::min<size_t>(x.size(), 900))] = uint8_t(dice()); if (k % 5 == 0) x.resize(dice() % x.size()); Good(x, s.kind); }
    }
    std::string text = "base\tcolor=1\ntexto\ttexto=hola ñ\n", c = "LWCREA1\n"; uint32_t len = uint32_t(text.size()); c.append((char*)&len, 4); c += text; auto bytes = [](const std::string& s) { return Data(s.begin(), s.end()); }; is("creación", Good(bytes(c), dentro::CREATION)); is("creación con algo detrás no vale", !Good(bytes(c + "MZ programa"), dentro::CREATION)); auto w = c; w[20] = 1; is("con caracteres de control no vale", !Good(bytes(w), dentro::CREATION));
    auto j = Load(dir + "/imagen.jpg"); uint32_t jl = uint32_t(j.size()); auto p = c; p.append((char*)&jl, 4); p.append(j.begin(), j.end()); is("creación con imagen", Good(bytes(p), dentro::CREATION)); p[c.size() + 4] = 'M'; is("creación con otra cosa dentro no vale", !Good(bytes(p), dentro::CREATION));
    // Lo que se ve distinto en un reproductor que en otro: un trozo escondido por la lista de edición, otra velocidad, o relleno entre las imágenes.
    auto v = Load(dir + "/video.mp4"); auto find = [&](const char* t) { for (size_t i = 0; i + 4 < v.size(); i++) if (!memcmp(&v[i], t, 4)) return i; return size_t(0); }; size_t e = find("elst"), d = find("mdat");
    if (!e || !d) is("el vídeo de muestra trae lista de edición", false); else {
        auto x = v; x[e + 17] = 1; is("empezar más tarde no vale", !Good(x, dentro::VIDEO)); x = v; x[e + 21] = 2; is("a otra velocidad no vale", !Good(x, dentro::VIDEO)); x = v; x[e + 14] ^= 4; is("con otra duración no vale", !Good(x, dentro::VIDEO));
        x = v; size_t i = d + 4; for (int k = 0; k < 3; k++) i += 4 + (size_t(x[i]) << 24 | x[i + 1] << 16 | x[i + 2] << 8 | x[i + 3]); x[i + 4] = 12; is("con relleno no vale", !Good(x, dentro::VIDEO));
    }
    std::string mesh = "LWMESH1\n"; auto put = [&](uint32_t u) { mesh.append((char*)&u, 4); }; auto real = [&](float g) { mesh.append((char*)&g, 4); }; put(3); put(3); for (int k = 0; k < 3; k++) { real(k == 1); real(k == 2); real(0); put(0); real(0); real(0); put(0); } for (uint32_t k = 0; k < 3; k++) put(k);
    auto with = [&](std::string m) { auto q = c; uint32_t l = uint32_t(m.size()); q.append((char*)&l, 4); return bytes(q + m); }; is("creación con modelo", Good(with(mesh), dentro::CREATION)); is("un modelo con algo detrás no vale", !Good(with(mesh + "MZ"), dentro::CREATION)); mesh[mesh.size() - 4] = 3; is("un modelo con un punto que no existe no vale", !Good(with(mesh), dentro::CREATION));
    puts(bad ? "Archivos por dentro: hay fallos." : "Archivos por dentro: todo bien."); return bad;
}

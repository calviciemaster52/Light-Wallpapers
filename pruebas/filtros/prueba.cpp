// El medidor de volumen y el de destellos de filtros.h. Con un archivo de sonido en bruto (16 bits, estéreo, 48.000 Hz) solo dice lo que mide, para compararlo con otro programa.
#include "filtros.h"
#include <cstdio>
static int bad = 0; static void Is(const char* what, bool ok, double got) { printf("%s %s (%.2f)\n", ok ? "bien " : "FALLO", what, got); bad += !ok; }
static std::vector<short> Tone(double secs, double db, double hz = 997) { std::vector<short> q; double a = std::pow(10, db / 20) * 32767; for (int i = 0; i < int(secs * 48000); i++) { auto v = short(a * std::sin(i * hz * 6.283185307 / 48000)); q.push_back(v); q.push_back(v); } return q; }
static Loud Of(const std::vector<short>& q) { Loud l; l.Feed(q.data(), q.size() / 2); return l; }
static bool Blinks(double hz, float low, float high, int cells, double fps = 30) { Flash f; float v[Flash::W * Flash::H]; for (int k = 0; k < int(fps * 4); k++) { for (int i = 0; i < Flash::W * Flash::H; i++) v[i] = i < cells && int(k / fps * hz * 2) % 2 ? high : low; f.Feed(v, k / fps); } return f.bad; }
int main(int n, char** v) {
    if (n > 1) { FILE* f = fopen(v[1], "rb"); if (!f) return 1; Loud l; std::vector<short> q(9600); while (size_t r = fread(q.data(), 4, 4800, f)) l.Feed(q.data(), r); fclose(f); printf("%.1f %.1f %.3f\n", l.Whole(), l.Most(), l.Gain()); return 0; }
    auto t = Of(Tone(5, -20)); Is("un tono de -20 mide -20", std::abs(t.Whole() + 20) < .2, t.Whole()); Is("lo normal no se toca", t.Gain() == 1, t.Gain());
    auto loud = Of(Tone(5, 0)); double after = loud.Whole() + 20 * std::log10(loud.Gain()); Is("a todo volumen se baja", after < -15.8, after);
    auto q = Tone(20, -40), s = Tone(1, 0, 3000); q.insert(q.end(), s.begin(), s.end()); auto jump = Of(q); after = jump.Most() + 20 * std::log10(jump.Gain()); Is("un susto al final también", after < -10.8, after);
    auto blip = Tone(.2, 0); auto b = Of(blip); Is("un golpe muy corto también", b.Gain() < .4, b.Gain()); Is("el silencio se queda igual", Of(std::vector<short>(96000)).Gain() == 1, 1); Is("sin sonido tampoco falla", Loud().Gain() == 1, 1);
    int all = Flash::W * Flash::H; Is("luz estroboscópica", Blinks(8, 0, 1, all), 8); Is("en un tercio de la pantalla", Blinks(5, .1f, .6f, all / 3), 5); Is("un parpadeo por segundo vale", !Blinks(1, 0, 1, all), 1); Is("tres por segundo valen", !Blinks(3, 0, 1, all), 3); Is("en una esquina vale", !Blinks(8, 0, 1, all / 6), 8); Is("apenas se nota y vale", !Blinks(8, .4f, .45f, all), 8);
    Shape z; auto fits = [&](double secs, double w, double h, double fps) { z = {}; return FitFilm(secs, w, h, fps, 50 << 20, z) && z.rate * secs / 8 < 50 << 20; }; Is("medio minuto en 1080p cabe sin encoger", fits(30, 1920, 1080, 30) && z.h >= 1080, z.h); Is("dos minutos en 1080p también caben", fits(120, 1920, 1080, 30) && z.h >= 1080, z.h);
    Is("10 segundos en 4K siguen en 4K", fits(10, 3840, 2160, 30) && z.h == 2160, z.h); Is("un minuto en 4K se encoge", fits(60, 3840, 2160, 60) && z.h < 2160, z.h); Is("media hora no cabe", !fits(1800, 1920, 1080, 30), 1800); Is("sin duración no vale", !fits(0, 1920, 1080, 30), 0);
    puts(bad ? "Filtros: hay fallos" : "Filtros: todo bien."); return bad != 0;
}

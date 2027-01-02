// Prueba que todos los comportamientos se leen y aguantan diez segundos, en los dos idiomas:
// g++ -std=c++20 -O1 -fsanitize=address,undefined -Isrc pruebas/guion/comportamientos.cpp src/guion*.cpp -o /tmp/comp && /tmp/comp
#include "guion.h"
#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "comportamientos.h"
bool Spanish() { return true; }
struct Toy : guion::World { std::map<std::string, int> id; std::vector<double> v; std::string text = "Hola"; int Count() override { return 1; } int Named(const std::string& s) override { return s == "esta" || s == "this" ? 0 : -1; }
    int Prop(int, const std::string& s) override { static const char* const ok[] = {"x", "y", "giro", "turn", "escala", "size", "ancho", "width", "alto", "height", "opacidad", "opacity", "color", "colour"}; for (auto o : ok) if (s == o) { auto [i, n] = id.emplace(s, (int)v.size()); if (n) v.push_back(s == "x" || s == "y" ? .5 : 1); return i->second; } return -1; }
    double Get(int, int p) override { return v[p]; } void Set(int, int p, double d) override { v[p] = d; } std::string Text(int) override { return text; } void SetText(int, const std::string& s) override { text = s; } double Band(int k) override { return .5 + .5 * std::sin(k + in[0]); } };
int main() {
    setlocale(LC_ALL, "C.UTF-8"); int bad = 0; long long most = 0; for (auto& d : kDeeds) for (bool es : {true, false}) {
        auto code = DeedCode(d.code, es); guion::Machine m; Toy w; std::vector<guion::Fault> why; if (!m.Load(code, &why)) { bad++; printf("FALLO «%ls» (%s), línea %d: %ls\n%s\n", d.es, es ? "es" : "en", why[0].line + 1, why[0].what.c_str(), code.c_str()); continue; }
        size_t top = 0; for (int i = 0; i < 300; i++) { w.in[guion::I_T] = i / 30. - 4; w.in[guion::I_DT] = 1 / 30.; w.in[guion::I_MX] = .5 + .4 * std::sin(i * .05); w.in[guion::I_MY] = .4; w.in[guion::I_DOWN] = i % 40 == 20; w.in[guion::I_BASS] = w.in[guion::I_VOL] = .5 + .5 * std::sin(i * .3); w.in[guion::I_ASPECT] = 1.78; w.in[guion::I_HOUR] = i % 24; if (!m.Frame(w)) { bad++; printf("FALLO «%ls» (%s) en la imagen %d, línea %d: %ls\n", d.es, es ? "es" : "en", i, m.fault.line + 1, m.fault.what.c_str()); break; } most = std::max(most, m.spent); top = std::max(top, m.shapes.size()); }
        if (d.group == 5 && !top) { bad++; printf("FALLO «%ls» no dibuja nada\n", d.es); } for (double x : w.v) if (!std::isfinite(x)) { bad++; printf("FALLO «%ls» da un valor imposible\n", d.es); }
    }
    printf("%d comportamientos en dos idiomas, %lld pasos el que más\n%s\n", int(sizeof kDeeds / sizeof *kDeeds), most, bad ? "HAY FALLOS" : "Todo bien."); return bad != 0;
}

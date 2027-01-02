// Prueba que todas las recetas se leen en los dos idiomas, y con «escribir» prepara las creaciones que luego dibuja probar.ps1:
// g++ -std=c++20 -O1 -Isrc pruebas/guion/recetas.cpp src/guion*.cpp -o /tmp/rec && /tmp/rec escribir pruebas/guion/muestras.txt
#include "guion.h"
#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "comportamientos.h"
#include "recetas.h"
bool Spanish() { return true; }
static int bad = 0; static void Look(const char* what, int n, const std::string& code, bool pixel) { std::vector<guion::Fault> w; if (pixel) w = guion::ToPixel(code).faults; else { guion::Machine m; m.Load(code, &w); } for (auto& f : w) { bad++; printf("FALLO %s %d, línea %d: %ls\n%s\n", what, n, f.line + 1, f.what.c_str(), code.c_str()); } }
static std::string Pack(const std::string& code) { std::string r = "1|prueba||"; for (char c : code) if (c == '\n') r += "\\n"; else if (c == '\t') r += "  "; else if (c == '\\') r += "\\\\"; else r += c; return r; }
int main(int n, char** v) {
    setlocale(LC_ALL, "C.UTF-8"); FILE* f = n > 2 ? fopen(v[2], "wb") : nullptr; const char* sky = "base\testilo=1\tcolor=0x0B1230\tcolor2=0x2A3F7A", *shape = "forma\testilo=3\tx=0.5\ty=0.5\tw=0.24\th=0.36\tcolor=0xF0B46A", *stripes = "generador\testilo=18\tmezcla=2\topacidad=0.8";
    auto put = [&](const char* name, int k, bool es, const std::string& body) { if (f) fprintf(f, "%s%d%s\t%s\n", name, k, es ? "" : "en", body.c_str()); };
    auto line = [](std::string s) { return s + "@@"; };
    for (bool es : {true, false}) {
        int k = 0; for (auto& d : kDeeds) { auto c = DeedCode(d.code, es); Look("comportamiento", k, c, false); if (es) put("vida", k, es, line(sky) + shape + "\tguion=" + Pack(c)); k++; }
        k = 0; for (auto& r : kRecipes) { auto c = DeedCode(r.code, es); Look("receta", k, c, r.kind); put("receta", k, es, r.kind ? line(sky) + line(shape) + line(stripes) + "ajuste\tfx=propio\tfxcodigo=" + Pack(c) : line(sky) + (c.find("\"Luna\"") != c.npos ? line("forma\testilo=1\tx=0.3\ty=0.3\tnombre=Luna") : "") + shape + "\tguion=" + Pack(c)); if (r.kind && es && !guion::ToPixel(c).reads && c.find("color = color") == c.npos) put("propio", k, es, line(sky) + "generador\testilo=34\tcodigo=" + Pack(c)); k++; }
        k = 0; for (auto s : {kFirst, kFirstFx, kFirstGen}) { auto c = DeedCode(s, es); Look("inicio", k, c, k > 0); if (es) put("inicio", k, es, k == 0 ? line(sky) + shape + "\tguion=" + Pack(c) : k == 1 ? line(sky) + line(shape) + "ajuste\tfx=propio\tfxcodigo=" + Pack(c) : line(sky) + "generador\testilo=34\tcodigo=" + Pack(c)); k++; }
    }
    if (f) fclose(f); printf("%d recetas en dos idiomas\n%s\n", int(std::size(kRecipes)), bad ? "HAY FALLOS" : "Todo bien."); return bad != 0;
}

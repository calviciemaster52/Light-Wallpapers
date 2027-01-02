// Prueba del lector de JSON, sin Windows: g++ -std=c++20 -g -fsanitize=address,undefined pruebas/json/prueba.cpp -o /tmp/json && /tmp/json
#include "../../src/json.h"
#include <cstdio>
#include <random>

static int bad = 0;
static void Is(const char* what, bool ok) { if (!ok) { bad++; printf("MAL: %s\n", what); } }

int main() {
    Json j; Is("objeto", Json::Read(R"( {"a":1,"b":[true,false,null,"x"],"c":{"d":-2.5e1}} )", j)); Is("número", j["a"].whole(0, 9) == 1); Is("lista", j["b"].list.size() == 4 && j["b"].list[0].flag && j["b"].list[3].text == "x"); Is("dentro", j["c"]["d"].number == -25); Is("lo que falta", !j["z"]["y"].has("x") && j["z"].text.empty());
    Is("escapes", Json::Read("\"\\u00f1\\n\\\"\\ud83d\\ude00\"", j) && j.text == "\xC3\xB1\n\"\xF0\x9F\x98\x80"); Is("recorte", Json::Read("1e300", j) && j.whole(0, 50) == 50 && Json::Read("-7", j) && j.whole(0, 50) == 0);
    for (auto s : {"", "{", "[1,", "[1 2]", "{\"a\"}", "{\"a\":}", "\"\\x\"", "\"\\ud800\"", "\"\\udc00\"", "\"\\u0000\"", "\"a", "tru", "nul", "1 2", "{\"a\":1,}", "[,]", "-", "+1", "nan", "inf", "\"a\nb\""}) Is(s, !Json::Read(s, j));
    Is("profundo", !Json::Read(std::string(5000, '['), j)); { std::string s = "["; for (int k = 0; k < 30000; k++) s += "1,"; Is("enorme", !Json::Read(s + "1]", j)); }
    for (std::string s : {"ñ \"comillas\" \\ barra", "\x01\x1f\t\n", ""}) Is("ida y vuelta", Json::Read(Json::Quote(s), j) && j.text == s);
    std::mt19937 r(7); const std::string base = R"({"pagina":1,"mas":true,"fondos":[{"id":"ola-1a2b3c4d","titulo":"Ol\u00e1","categorias":["Espacio","Otros"],"nota":4.5,"usuario":null}]})";
    for (int k = 0; k < 200000; k++) { auto s = base; for (int n = 1 + r() % 4; n--;) { size_t at = r() % s.size(); switch (r() % 3) { case 0: s[at] = char(r()); break; case 1: s.erase(at, 1 + r() % 5); break; default: s.insert(at, 1, "{}[]\",:\\u0"[r() % 10]); } if (s.empty()) s = "x"; } Json::Read(s, j); }      // basura: que no se salga de la memoria
    printf(bad ? "%d mal\n" : "json: todo bien\n", bad); return bad != 0;
}

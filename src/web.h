// Lo que comparten comunidad.cpp y nube.cpp para hablar con el servidor de cuentas. Nadie más lo necesita.
#pragma once
#include "comunidad.h"
#include "json.h"

namespace Web {
static const int kRounds = 600000;      // vueltas al estirar la contraseña
void Wipe(std::string& s);
std::string Hex(const BYTE* p, size_t n); bool Bytes(const std::string& s, std::vector<BYTE>& out); bool OnlyHex(const std::string& s, size_t n);
std::string Salt(); std::string Stretch(const std::wstring& pass, const std::string& salt, int rounds);

// Un objeto JSON pequeño, campo a campo. Se borra al terminar, porque puede llevar la contraseña estirada.
struct Body {
    std::string s = "{"; Body& Raw(const char* k, const std::string& v) { if (s.size() > 1) s += ','; s += Json::Quote(k) + ":" + v; return *this; } Body& Add(const char* k, const std::string& v) { return Raw(k, Json::Quote(v)); } Body& Add(const char* k, const std::wstring& v) { return Add(k, Utf8(v)); }
    Body& Code(const std::wstring& c) { std::wstring k; for (auto x : c) if (x != L' ') k += x; return k.empty() ? *this : Add("codigo", k); } std::string End() { return s + "}"; } ~Body() { Wipe(s); }
};
Fault Failed(int status, const Json& j);
Fault Ask(const wchar_t* verb, const std::wstring& path, const std::string& body, Json& out, bool auth, HANDLE cancel = nullptr, int seconds = 20, const wchar_t* type = L"application/json");
Fault SaltOf(const std::wstring& user, std::string& salt, int& rounds); Fault MyKey(const std::wstring& pass, std::string& key);      // lo que se manda en vez de la contraseña
}

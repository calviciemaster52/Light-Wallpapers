// Lector de JSON mínimo, para lo que contesta el servidor de cuentas. Nada de lo que llega se da por bueno: hay tope de profundidad
// y de elementos, y todo lo que falte o sea de otro tipo se lee como vacío. Se prueba con pruebas\json.
#pragma once
#include <charconv>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

struct Json {
    enum Kind { NONE, FLAG, NUMBER, TEXT, LIST, MAP } kind = NONE;
    bool flag = false; double number = 0; std::string text; std::vector<Json> list; std::vector<std::pair<std::string, Json>> map;

    const Json& operator[](const char* key) const { static const Json none; for (auto& [k, v] : map) if (k == key) return v; return none; }
    bool has(const char* key) const { return (*this)[key].kind != NONE; }
    long long whole(long long low, long long high) const { return kind != NUMBER || !(number >= double(low)) ? low : number > double(high) ? high : (long long)number; }      // siempre dentro de lo que se espera
    static bool Read(const std::string& s, Json& out) { const char *p = s.data(), *e = p + s.size(); int left = 20000; out = {}; if (!Value(p, e, out, 0, left)) { out = {}; return false; } Skip(p, e); if (p != e) { out = {}; return false; } return true; }

    // Para escribir: un texto con sus comillas y lo especial protegido.
    static std::string Quote(const std::string& s) {
        std::string r = "\""; for (unsigned char c : s) { if (c == '"' || c == '\\') { r += '\\'; r += char(c); } else if (c < 32) { static const char h[] = "0123456789abcdef"; r += "\\u00"; r += h[c >> 4]; r += h[c & 15]; } else r += char(c); } return r + '"';
    }

private:
    static void Skip(const char*& p, const char* e) { while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
    static bool Word(const char*& p, const char* e, const char* w) { size_t n = strlen(w); if (size_t(e - p) < n || memcmp(p, w, n)) return false; p += n; return true; }
    static bool Hex(const char*& p, const char* e, unsigned& v) { if (e - p < 4) return false; v = 0; for (int k = 0; k < 4; k++) { char c = *p++; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) return false; v = v << 4 | unsigned(d); } return true; }
    static void Put(std::string& s, unsigned c) {
        if (c < 0x80) s += char(c); else if (c < 0x800) { s += char(0xC0 | c >> 6); s += char(0x80 | (c & 63)); } else if (c < 0x10000) { s += char(0xE0 | c >> 12); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); }
        else { s += char(0xF0 | c >> 18); s += char(0x80 | (c >> 12 & 63)); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); }
    }
    static bool Text(const char*& p, const char* e, std::string& s) {
        if (p >= e || *p != '"') return false; p++;
        while (p < e && *p != '"') {
            unsigned char c = (unsigned char)*p++; if (c < 32) return false; if (c != '\\') { s += char(c); continue; } if (p >= e) return false;
            switch (*p++) {
            case '"': s += '"'; break; case '\\': s += '\\'; break; case '/': s += '/'; break; case 'b': s += '\b'; break; case 'f': s += '\f'; break; case 'n': s += '\n'; break; case 'r': s += '\r'; break; case 't': s += '\t'; break;
            case 'u': { unsigned v = 0, w = 0; if (!Hex(p, e, v)) return false; if (v >= 0xD800 && v < 0xDC00) { if (e - p < 2 || p[0] != '\\' || p[1] != 'u') return false; p += 2; if (!Hex(p, e, w) || w < 0xDC00 || w > 0xDFFF) return false; v = 0x10000 + ((v - 0xD800) << 10) + (w - 0xDC00); } else if (v >= 0xDC00 && v < 0xE000) return false; if (!v) return false; Put(s, v); break; }
            default: return false; }
        }
        if (p >= e) return false; p++; return true;
    }
    static bool Value(const char*& p, const char* e, Json& v, int deep, int& left) {
        Skip(p, e); if (p >= e || deep > 12 || --left < 0) return false;
        if (*p == '"') { v.kind = TEXT; return Text(p, e, v.text); }
        if (*p == 't') { v.kind = FLAG; v.flag = true; return Word(p, e, "true"); } if (*p == 'f') { v.kind = FLAG; return Word(p, e, "false"); } if (*p == 'n') return Word(p, e, "null");
        if (*p == '[') { p++; v.kind = LIST; Skip(p, e); if (p < e && *p == ']') { p++; return true; } for (;;) { v.list.emplace_back(); if (!Value(p, e, v.list.back(), deep + 1, left)) return false; Skip(p, e); if (p >= e) return false; if (*p == ',') { p++; continue; } if (*p == ']') { p++; return true; } return false; } }
        if (*p == '{') { p++; v.kind = MAP; Skip(p, e); if (p < e && *p == '}') { p++; return true; } for (;;) { Skip(p, e); v.map.emplace_back(); if (!Text(p, e, v.map.back().first)) return false; Skip(p, e); if (p >= e || *p++ != ':') return false; if (!Value(p, e, v.map.back().second, deep + 1, left)) return false; Skip(p, e); if (p >= e) return false; if (*p == ',') { p++; continue; } if (*p == '}') { p++; return true; } return false; } }
        if (*p != '-' && (*p < '0' || *p > '9')) return false; v.kind = NUMBER; auto r = std::from_chars(p, e, v.number); if (r.ec != std::errc()) return false; p = r.ptr; return true;
    }
};

// Entender lo que se escribe en el buscador («quita el sonido», «volumen al 30», «fondo de nieve»). Solo cuentas con texto: no depende de Windows, no usa
// internet y se prueba aparte (pruebas\entender). Lo que se puede hacer y cómo se enseña está en buscador.h.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

struct Ask {
    std::vector<std::wstring> words, verbs;      // lo que se busca, y lo que se quiere hacer con ello
    int will = 0;                                // 1 encender o poner, -1 apagar o quitar, 0 no lo dice
    int number = -1, minutes = -1;               // un número suelto («al 30») y, si es un tiempo, en minutos
    bool empty() const { return words.empty() && verbs.empty(); }
};

// En minúsculas, sin acentos, y con un solo espacio entre palabras.
static std::wstring Simple(const std::wstring& s) {
    static const char* const from = "aaaaaaaceeeeiiiidnooooo ouuuuyts";      // de la À (0xC0) a la ß; las minúsculas van 32 después
    std::wstring r;
    for (wchar_t c : s) {
        if (c >= L'A' && c <= L'Z') c += 32;
        else if (c >= 0xC0 && c <= 0xFF) c = c == 0xD7 || c == 0xF7 ? L' ' : wchar_t(from[(c - 0xC0) & 31]);
        bool word = (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c > 0x2FF;
        if (c >= 0x2000 && c < 0x3000) word = false;      // comillas, rayas y flechas
        if (word) r += c; else if (!r.empty() && r.back() != L' ') r += L' ';
    }
    while (!r.empty() && r.back() == L' ') r.pop_back();
    return r;
}
static std::vector<std::wstring> Words(const std::wstring& plain) {
    std::vector<std::wstring> v; size_t i = 0;
    while (i < plain.size()) { auto e = std::min(plain.find(L' ', i), plain.size()); if (e > i) v.push_back(plain.substr(i, e - i)); i = e + 1; }
    return v;
}
static bool OneOf(const std::wstring& list, const std::wstring& w) { return (L" " + list + L" ").find(L" " + w + L" ") != std::wstring::npos; }

// La palabra sin su final: «pantallas», «pantalla»; «mover», «mueve» no, que para eso están los sinónimos.
static std::wstring Root(const std::wstring& w) {
    static const wchar_t* const ends[] = {L"iendo", L"ando", L"arlo", L"arla", L"arme", L"ar", L"er", L"ir", L"as", L"os", L"es", L"an", L"en", L"a", L"e", L"o", L"s"};
    for (auto e : ends) { std::wstring t = e; if (w.size() >= t.size() + 3 && w.compare(w.size() - t.size(), t.size(), t) == 0) return w.substr(0, w.size() - t.size()); }
    return w;
}
// Cuántas letras hay que cambiar, añadir, quitar o cruzar para pasar de una a otra; a partir de «most» ya da igual.
static int Apart(const std::wstring& a, const std::wstring& b, int most) {
    int n = int(a.size()), m = int(b.size()); if (n > 40 || m > 40 || n - m > most || m - n > most) return most + 1;
    int rows[3][42]; for (int j = 0; j <= m; j++) rows[0][j] = j;
    for (int i = 1; i <= n; i++) {
        int *now = rows[i % 3], *up = rows[(i + 2) % 3], *up2 = rows[(i + 1) % 3]; now[0] = i;
        for (int j = 1; j <= m; j++) {
            now[j] = std::min({up[j] + 1, now[j - 1] + 1, up[j - 1] + (a[i - 1] != b[j - 1])});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) now[j] = std::min(now[j], up2[j - 2] + 1);
        }
    }
    return rows[n % 3][m];
}
// Cuánto se parecen lo escrito y una palabra conocida, de 0 a 1.
static float Alike(const std::wstring& typed, const std::wstring& known) {
    if (typed == known) return 1;
    if (typed.size() >= 3 && known.size() >= 3 && Root(typed) == Root(known)) return .92f;
    if (known.compare(0, typed.size(), typed) == 0) return typed.size() > 1 ? .8f : .5f;      // a medio escribir
    if (typed.size() < 4 || known.size() < 4 || typed[0] < L'a' || known[0] < L'a') return 0;      // los números no se adivinan
    int most = typed.size() >= 8 ? 2 : 1, d = Apart(typed, known, most); if (d <= most) return d == 1 ? .65f : .5f;
    if (typed.size() > 4) for (size_t n : {typed.size(), typed.size() + 1}) if (known.size() > n && Apart(typed, known.substr(0, n), 1) <= 1) return .5f;      // a medio escribir y con una errata
    return 0;
}

static Ask Understand(const std::wstring& text) {
    static const std::wstring on = L"pon ponme ponle ponlo poner activa activar activame enciende encender encendido quiero mostrar muestra usa usar reanudar reanuda seguir sigue volver on enable show use resume want set put add turn";
    static const std::wstring off = L"quita quitar quitame quitale apaga apagar apagado desactiva desactivar oculta ocultar esconde esconder silencia silenciar calla callar pausa pausar detener deten parar sin no off disable hide mute stop pause without remove dont";
    static const std::wstring idle = L"el la los las lo un una unos unas de del al a en con que se me mi mis tu tus su y o es por para como cuando cada este esta esto favor puedo puedes hacer haz hazme deja dejar the an of to in on my your it is i can how do and or for with please make me every each mas muy more very";
    Ask q; auto all = Words(Simple(text)); int sign = 1; bool said = false;
    for (size_t k = 0; k < all.size(); k++) {
        auto& w = all[k];
        bool digits = std::all_of(w.begin(), w.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; });
        if (digits) { if (w.size() < 5) q.number = std::stoi(w); continue; }
        size_t d = 0; while (d < w.size() && w[d] >= L'0' && w[d] <= L'9') d++;
        if (d && d < 5 && OneOf(L"fps min mins h hz pct", w.substr(d))) { q.number = std::stoi(w.substr(0, d)); w = w.substr(d); }      // «60fps», «15min»
        if (k == 0 && all.size() > 1 && (w == L"para" || w == L"pare")) { sign = -sign; said = true; q.verbs.push_back(L"parar"); continue; }      // «para el fondo»: aquí es una orden
        if (OneOf(off, w)) { sign = -sign; said = true; q.verbs.push_back(w); continue; }
        if (OneOf(on, w) && !(w == L"on" && !said && k + 1 < all.size() && k > 0 && all[k - 1] != L"turn")) { said = true; q.verbs.push_back(w); continue; }
        if (OneOf(idle, w)) continue;
        if (k && OneOf(L"funciona va works working", w) && OneOf(L"no not dont doesnt isnt", all[k - 1])) { q.words.push_back(L"averia"); continue; }      // «no funciona» es lo contrario de «cómo funciona»
        int unit = OneOf(L"min mins minuto minutos minute minutes", w) ? 1 : OneOf(L"h hora horas hour hours", w) ? 60 : OneOf(L"dia dias day days", w) ? 1440 : 0;
        if (unit) { bool half = k && OneOf(L"media half", all[k - 1]); if (half && !q.words.empty()) q.words.pop_back(); q.minutes = half ? unit / 2 : unit * (q.number > 0 ? q.number : 1); }
        q.words.push_back(w);
    }
    if (said) q.will = sign;
    return q;
}

// Lo que se puede encontrar: su nombre y otras formas de llamarlo. Se prepara una vez, al abrir el buscador.
struct Named { std::vector<std::wstring> name, more; };
static Named Learn(const std::wstring& name, const std::wstring& more) { return {Words(Simple(name)), Words(Simple(more))}; }
static float Best(const std::wstring& w, const Named& k) {
    float best = 0; for (auto& n : k.name) best = std::max(best, Alike(w, n)); for (auto& n : k.more) best = std::max(best, .9f * Alike(w, n)); return best;
}
// De 0 (no tiene que ver) a poco más de 1. Todas las palabras cuentan; los verbos ayudan pero no mandan, salvo que no haya nada más.
static float Score(const Ask& q, const Named& k) {
    if (q.empty()) return 0;
    float sum = 0; int missed = 0; auto& main = q.words.empty() ? q.verbs : q.words;
    for (auto& w : main) { float b = Best(w, k); if (b < .45f) missed++; sum += b; }
    if (missed * 3 > int(main.size())) return 0;      // se perdona una de cada tres
    float s = sum / main.size() * (1 - .3f * missed);
    if (!q.words.empty()) for (auto& w : q.verbs) s += .15f * Best(w, k);
    if (q.words.size() == k.name.size()) s += .04f;      // lo ha escrito entero
    return s;
}
// Cómo debe quedar algo que se enciende y se apaga. «reverse»: su nombre ya es una negación, como «Ocultar iconos»: «quita los iconos» la enciende.
static bool Wanted(const Ask& q, bool now, bool reverse) { return q.will ? (q.will > 0) != reverse : !now; }

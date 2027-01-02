#include "common.h"
#include <cstdarg>
#include <cstdio>
#include <algorithm>
#include <atomic>
#include <set>
#include <shlobj_core.h>

std::wstring ExePath() {
    static std::wstring s = [] {
        std::wstring b(32768, 0);
        b.resize(GetModuleFileNameW(nullptr, b.data(), (DWORD)b.size()));
        return b;
    }();
    return s;
}
std::wstring BaseDir()    { auto s = ExePath(); return s.substr(0, s.find_last_of(L'\\') + 1); }
std::wstring DataDir() {
    static std::wstring s = [] {
        PWSTR p = nullptr, q = nullptr; auto d = BaseDir(); bool loose = SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &q)) && !_wcsicmp((std::wstring(q) + L"\\").c_str(), d.c_str()); CoTaskMemFree(q);
        if ((loose || !Exists(d + L"config.ini")) && SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) {
            d = std::wstring(p) + L"\\" APP_NAME + (Trial() ? L" Prueba\\" : L"\\"); CreateDirectoryW(d.c_str(), nullptr);
        }
        CoTaskMemFree(p); return d;
    }();
    return s;
}
std::wstring LibraryDir() { return DataDir() + L"fondos\\"; }
const void* Resource(const wchar_t* name, DWORD& size) {
    HRSRC r = FindResourceW(nullptr, name, RT_RCDATA); size = r ? SizeofResource(nullptr, r) : 0;
    return r ? LockResource(LoadResource(nullptr, r)) : nullptr;
}
bool Trial() { static bool on = GetEnvironmentVariableW(L"FONDO_PRUEBA", nullptr, 0) > 0; return on; }
bool Tracing() { static bool on = GetEnvironmentVariableW(L"FONDO_TRAZA", nullptr, 0) > 0; return on; }
bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

// Un config.ini hecho a mano en el Bloc de notas no es UTF-16, y ahí Windows guarda «?» en vez de cada letra que no cabe en la página de códigos: los
// fondos con ese nombre dejarían de encontrarse. Se pasa a UTF-16 una vez, en un archivo aparte que lo sustituye entero; si no se puede, se queda como está.
static void CfgUnicode(const std::wstring& f) {
    HANDLE one = CreateMutexW(nullptr, FALSE, L"Local\\LightWallpapersAjustes"); if (one) WaitForSingleObject(one, 3000); std::string b; DWORD n = 0; LARGE_INTEGER z{}; bool ok = false;      // dos procesos a la vez: el segundo ya lo encuentra hecho
    if (HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); h != INVALID_HANDLE_VALUE) { if (GetFileSizeEx(h, &z) && z.QuadPart && z.QuadPart < 4 << 20) { b.resize(size_t(z.QuadPart)); ok = ReadFile(h, b.data(), DWORD(b.size()), &n, nullptr) && n == b.size(); } CloseHandle(h); }
    if (ok && b.find_first_not_of('\0') == b.npos) b = "[fondo]\r\n";      // todo ceros: así lo deja un corte de luz al guardar. Sin esto seguiría siendo «de otro formato» para siempre
    if (ok && b.rfind("\xFF\xFE", 0) && b.find('\0') == b.npos) {
        if (!b.rfind("\xEF\xBB\xBF", 0)) b.erase(0, 3); std::wstring w; for (UINT cp : {UINT(CP_UTF8), UINT(CP_ACP)}) if (int k = MultiByteToWideChar(cp, cp == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0, b.data(), int(b.size()), nullptr, 0)) { w.resize(k); MultiByteToWideChar(cp, 0, b.data(), int(b.size()), w.data(), k); break; }
        auto t = f + L".nuevo"; HANDLE h = w.empty() && !b.empty() ? INVALID_HANDLE_VALUE : CreateFileW(t.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) { w.insert(0, 1, L'\xFEFF'); DWORD size = DWORD(w.size() * 2); ok = WriteFile(h, w.data(), size, &n, nullptr) && n == size && FlushFileBuffers(h); CloseHandle(h); if (!ok || !MoveFileExW(t.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING)) DeleteFileW(t.c_str()); }
    }
    if (one) { ReleaseMutex(one); CloseHandle(one); }
}
static const std::wstring& CfgPath() {
    static std::wstring p = [] {
        auto f = DataDir() + L"config.ini";
        // Con BOM UTF-16 Windows guarda bien las rutas con acentos.
        WIN32_FILE_ATTRIBUTE_DATA a{}; if (!GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &a) || !(a.nFileSizeLow | a.nFileSizeHigh)) {      // también si está vacío: así lo crea quien lo lleva en un USB
            HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr); LARGE_INTEGER z{};
            if (h != INVALID_HANDLE_VALUE) { if (GetFileSizeEx(h, &z) && !z.QuadPart) { const wchar_t head[] = L"\xFEFF[fondo]\r\n"; DWORD n; WriteFile(h, head, sizeof(head) - 2, &n, nullptr); } CloseHandle(h); }
        } else CfgUnicode(f);
        return f;
    }();
    return p;
}
// Windows relee el archivo entero en cada consulta. Aquí se guarda ya leído y solo se vuelve a leer si ha cambiado, lo haya cambiado quien lo
// haya cambiado: lo comparten varios procesos. Escribir lo sigue haciendo Windows, que se ocupa de que nadie lea a medias.
struct Part { std::vector<std::pair<std::wstring, std::wstring>> list; std::map<std::wstring, size_t> at; };
static struct { SRWLOCK lock = SRWLOCK_INIT; std::map<std::wstring, Part> parts; ULONGLONG stamp = 0, size = 0, seen = 0; bool good = false, foreign = false, young = false, had = false, stuck = false; } Ini;
bool CfgOften = false;      // en las ventanas, que preguntan cientos de veces por repintado: se mira si ha cambiado como mucho cada 15 ms
static std::wstring Low(std::wstring s) { CharLowerBuffW(s.data(), (DWORD)s.size()); return s; }
static bool IniStamp(ULONGLONG& t, ULONGLONG& z) { WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(CfgPath().c_str(), GetFileExInfoStandard, &a)) return false; t = (ULONGLONG(a.ftLastWriteTime.dwHighDateTime) << 32) | a.ftLastWriteTime.dwLowDateTime; z = (ULONGLONG(a.nFileSizeHigh) << 32) | a.nFileSizeLow; return true; }
// Un USB en FAT apunta las horas de dos en dos segundos: dos cambios seguidos pueden llevar la misma. Recién escrito, no vale como prueba.
static bool Coarse(ULONGLONG t) { if (t % 20000000) return false; FILETIME n; GetSystemTimeAsFileTime(&n); return ((ULONGLONG(n.dwHighDateTime) << 32) | n.dwLowDateTime) < t + 30000000; }
// La hora de un archivo avanza a saltos de hasta 16 ms: si se leyó recién escrito, otro cambio del mismo tamaño pudo llevar la misma hora. Esa lectura no vale como definitiva.
static bool Young(ULONGLONG t) { FILETIME n; GetSystemTimeAsFileTime(&n); ULONGLONG now = (ULONGLONG(n.dwHighDateTime) << 32) | n.dwLowDateTime; return (now > t ? now - t : t - now) < 1000000; }
static void IniRead() {      // con el candado puesto
    // Un antivirus o una copia de seguridad pueden tenerlo cogido más de un instante. Tomarlo por vacío sería peor que esperar: lo que se guardase después pisaría la lista de favoritos o el fondo de siempre.
    auto since = GetTickCount64(); bool held = false; auto taken = [](DWORD why) { return why == ERROR_SHARING_VIOLATION || why == ERROR_LOCK_VIOLATION; };
    for (int k = 0; held ? !Ini.stuck && GetTickCount64() - since < (Ini.had ? 2000 : 10000) : k < 40; k++) {      // otro proceso puede estar guardando justo ahora: se repite hasta verlo entero
        if (k) Sleep(5); held = false; ULONGLONG t = 0, z = 0, t2 = 0, z2 = 0; if (!IniStamp(t, z) || z > 16 << 20) continue; bool young = Young(t); HANDLE f = CreateFileW(CfgPath().c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) { if ((held = taken(GetLastError()))) k = 0; continue; }
        std::vector<wchar_t> b(size_t(z / 2)); DWORD n = 0; bool ok = b.empty() || (ReadFile(f, b.data(), DWORD(b.size() * 2), &n, nullptr) && n == b.size() * 2); if (!ok && (held = taken(GetLastError()))) k = 0; CloseHandle(f); if (!ok || !IniStamp(t2, z2) || t2 != t || z2 != z) continue;
        Ini.parts.clear(); Ini.stamp = t; Ini.size = z; Ini.young = young; Ini.good = Ini.had = true; Ini.stuck = false; Ini.foreign = !b.empty() && b[0] != 0xFEFF; if (Ini.foreign) return; Part* now = nullptr; auto trim = [](const wchar_t* p, const wchar_t* e) { while (p < e && (*p == L' ' || *p == L'\t')) p++; while (e > p && (e[-1] == L' ' || e[-1] == L'\t')) e--; return std::wstring(p, e); };
        for (size_t i = 1; i < b.size();) {
            size_t e = i; while (e < b.size() && b[e] != L'\n' && b[e] != L'\r') e++; auto l = trim(b.data() + i, b.data() + e); i = e + 1; if (l.empty() || l[0] == L';') continue; if (l[0] == L'[') { auto c = l.find(L']'); now = &Ini.parts[Low(l.substr(1, (c == l.npos ? l.size() : c) - 1))]; continue; }
            auto q = l.find(L'='); if (!now || q == l.npos) continue; auto key = trim(l.data(), l.data() + q), v = trim(l.data() + q + 1, l.data() + l.size()); if (v.size() > 1 && (v[0] == L'"' || v[0] == L'\'') && v.back() == v[0]) v = v.substr(1, v.size() - 2); if (now->at.emplace(Low(key), now->list.size()).second) now->list.push_back({key, v});
        }
        return;
    }
    Ini.good = false; Ini.stuck = held; if (held && Ini.had) return;      // sigue cogido: vale lo último que se leyó, y se vuelve a mirar en cada consulta, ya sin esperar
    Ini.foreign = true; Ini.had = false;      // no hay manera: que lo lea Windows
}
// Falso si el archivo lo ha escrito otro programa en otro formato, y entonces se pregunta a Windows.
template <class F> static bool IniAsk(F f) {
    auto now = GetTickCount64(); AcquireSRWLockShared(&Ini.lock); bool fresh = Ini.good && CfgOften && now - Ini.seen < 15; if (!fresh && Ini.good) { ULONGLONG t, z; fresh = IniStamp(t, z) && t == Ini.stamp && z == Ini.size && !Ini.young && !Coarse(t); if (fresh) Ini.seen = now; } if (fresh) { bool own = !Ini.foreign; if (own) f(Ini.parts); ReleaseSRWLockShared(&Ini.lock); return own; } ReleaseSRWLockShared(&Ini.lock);
    AcquireSRWLockExclusive(&Ini.lock); IniRead(); Ini.seen = now; bool own = !Ini.foreign; if (own) f(Ini.parts); ReleaseSRWLockExclusive(&Ini.lock); return own;
}
static bool IniGet(const wchar_t* sec, const std::wstring& k, std::wstring& v) {      // verdadero si está
    bool has = false; auto look = [&](auto& parts) { auto p = parts.find(Low(sec)); if (p == parts.end()) return; auto a = p->second.at.find(Low(k)); if (a != p->second.at.end()) { v = p->second.list[a->second].second; has = true; } };
    if (IniAsk(look)) return has; wchar_t b[2048]; GetPrivateProfileStringW(sec, k.c_str(), L"\x1", b, 2048, CfgPath().c_str()); if (b[0] == 1) return false; v = b; return true;
}
static void IniPut(const wchar_t* sec, const wchar_t* k, const wchar_t* v) { std::wstring one; if (v) { one = v; for (auto& c : one) if (c < 32 || (c > 126 && c < 160) || (c >= 0x2028 && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069)) c = L' '; v = one.c_str(); } 
    static std::atomic<bool> stuck{false};      // un antivirus o una copia de seguridad pueden tenerlo cogido un instante: se insiste, pero si no hay manera no se para la ventana en cada ajuste
    for (int i = 0;; i++) {
        AcquireSRWLockExclusive(&Ini.lock); bool ok = WritePrivateProfileStringW(sec, k, v, CfgPath().c_str()) != 0; DWORD why = GetLastError(); Ini.good = false; ReleaseSRWLockExclusive(&Ini.lock);
        if (ok) { stuck = false; return; } if (i < 80 && !stuck && (why == ERROR_SHARING_VIOLATION || why == ERROR_LOCK_VIOLATION)) { Sleep(25); continue; }
        if (v && !stuck.exchange(true)) Log(L"No se pudieron guardar los ajustes, error %lu", why); return;
    }
}
std::wstring CfgGet(const wchar_t* k, const wchar_t* def) { std::wstring v; return IniGet(L"fondo", k, v) ? v : def; }
std::wstring CfgIn(const wchar_t* sec, const std::wstring& k) { std::wstring v; IniGet(sec, k, v); return v; }
void CfgPut(const wchar_t* sec, const std::wstring& k, const wchar_t* v) { IniPut(sec, k.c_str(), v); }
std::vector<std::wstring> CfgKeys(const wchar_t* sec) {
    std::vector<std::wstring> r; if (IniAsk([&](auto& parts) { if (auto p = parts.find(Low(sec)); p != parts.end()) for (auto& [k, v] : p->second.list) r.push_back(k); })) return r;
    std::vector<wchar_t> b(65535); GetPrivateProfileStringW(sec, nullptr, L"", b.data(), (DWORD)b.size(), CfgPath().c_str()); for (auto p = b.data(); *p; p += wcslen(p) + 1) r.push_back(p); return r;
}
std::map<std::wstring, std::wstring> CfgAll(const wchar_t* sec) { std::map<std::wstring, std::wstring> r; if (!IniAsk([&](auto& parts) { if (auto p = parts.find(Low(sec)); p != parts.end()) for (auto& [k, v] : p->second.list) r.emplace(Low(k), v); })) for (auto& k : CfgKeys(sec)) r[Low(k)] = CfgIn(sec, k); return r; }
int  CfgInt(const wchar_t* k, int def) { std::wstring v; return IniGet(L"fondo", k, v) && !v.empty() ? _wtoi(v.c_str()) : def; }
void CfgSet(const wchar_t* k, const std::wstring& v) { IniPut(L"fondo", k, v.c_str()); }

void Log(const wchar_t* fmt, ...) {
    auto path = DataDir() + L"registro.txt";
    WIN32_FILE_ATTRIBUTE_DATA a;
    bool big = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a) && a.nFileSizeLow > 256 * 1024;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), big ? L"w, ccs=UTF-8" : L"a, ccs=UTF-8") || !f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fwprintf(f, L"%04d-%02d-%02d %02d:%02d:%02d  ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    va_list v; va_start(v, fmt); vfwprintf(f, fmt, v); va_end(v);
    fputwc(L'\n', f); fclose(f);
}

void LowImpact() {
    PROCESS_POWER_THROTTLING_STATE s{PROCESS_POWER_THROTTLING_CURRENT_VERSION,
        PROCESS_POWER_THROTTLING_EXECUTION_SPEED, PROCESS_POWER_THROTTLING_EXECUTION_SPEED};
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &s, sizeof s);
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
}

const std::vector<Scene>& Scenes() {
    static const std::vector<Scene> s = {
#ifdef PRIVADO
        PRIVADO_ESCENAS
#endif
        {L"ondas", L"Mar de puntos", L"Sea of dots", false, true}, {L"esfera", L"Esfera", L"Sphere", false, true}, {L"lluvia", L"Lluvia de noche", L"Night rain", true, true},
        {L"cosmos", L"Cosmos", L"Cosmos", false, true}, {L"aurora", L"Aurora", L"Aurora", true, true}};
    return s;
}
bool IsPicture(const std::wstring& id) { return id.rfind(L"imagen:", 0) == 0; }
bool NeedsPlayer(const std::wstring& id) { return IsAnimated(id) || (IsPicture(id) && CfgInt(L"barras", 0) > 0 && CfgInt(L"musica", 1)); }
bool IsAnimated(const std::wstring& id) { return id.rfind(L"escena:", 0) == 0 || IsCreation(id) || id.rfind(L"video:", 0) == 0 || (IsPicture(id) && (!CfgIn(L"vida", id).empty() || TouchMoves(id))); }
Look LookOf(const std::wstring& id) {
    Look l; auto v = CfgIn(L"color", id); if (!v.empty()) swscanf_s(v.c_str(), L"%d,%d,%d,%d", &l.light, &l.contrast, &l.color, &l.hue);
    for (int* p : {&l.light, &l.contrast, &l.color, &l.hue}) *p = std::clamp(*p, -100, 100); return l;
}
void SetLook(const std::wstring& id, const Look& l) { wchar_t b[64]; swprintf_s(b, L"%d,%d,%d,%d", l.light, l.contrast, l.color, l.hue); CfgPut(L"color", id, l.any() ? b : nullptr); }
bool Tunable(const std::wstring& id) { if (id == L"original") return false; for (auto& s : Scenes()) if (id == std::wstring(L"escena:") + s.id) return s.tunable; return true; }

// «.ligero.mp4» es la versión optimizada; mientras no existe se usa el archivo tal como llegó.
static const wchar_t* const kVideos[] = {L".ligero.mp4", L".mp4", L".mov", L".m4v", L".mkv", L".webm", L".avi", L".wmv", L".ts", L".m2ts", L".mts", L".mpg", L".mpeg", L".3gp", L".3g2", L".asf", L".flv", L".vob", L".ogv", L".f4v", L".divx", L".mxf", L".y4m"};
std::wstring VideoPath(const std::wstring& name) {
    for (auto e : kVideos) if (Exists(LibraryDir() + name + e)) return LibraryDir() + name + e;
    return L"";
}
std::vector<std::wstring> ListOf(const std::wstring& name) { std::vector<std::wstring> v; auto t = CfgIn(L"listas", name); for (size_t i = 0; i < t.size();) { auto e = std::min(t.find(L'|', i), t.size()); if (e > i) v.push_back(t.substr(i, e - i)); i = e + 1; } return v; }
bool InList(const std::wstring& name, const std::wstring& id) { return (L"|" + CfgIn(L"listas", name)).find(L"|" + id + L"|") != std::wstring::npos; }
void ListFlip(const std::wstring& name, const std::wstring& id) { bool in = InList(name, id); std::wstring t; for (auto& k : ListOf(name)) if (k != id) t += k + L"|"; if (!in) t += id + L"|"; CfgPut(L"listas", name, t.empty() ? L"|" : t.c_str()); }
bool SoundOn() { return CfgInt(L"sonido", 0) != 0 && CfgInt(L"volumen", 50) > 0; }
void PutSound(bool on) { if (on && CfgInt(L"volumen", 50) < 5) CfgSet(L"volumen", L"50"); CfgSet(L"sonido", on ? L"1" : L"0"); }
void PutVolume(int v) { v = std::clamp(v, 0, 100); if (v) CfgSet(L"volumen", std::to_wstring(v)); CfgSet(L"sonido", v ? L"1" : L"0"); }      // bajarlo del todo es apagarlo; se recuerda el volumen que había
std::wstring SoundPath(const std::wstring& name) { auto p = LibraryDir() + name + L".m4a"; return Exists(p) ? p : VideoPath(name); }
std::wstring PosterPath(const std::wstring& id, int w, int h, int fit) {
    auto c = id.find(L':');
    if (c == id.npos) return L"";
    auto kind = id.substr(0, c), name = id.substr(c + 1);
    if (!w && kind == L"creado") return LibraryDir() + L"_p_" + name + L".jpg";
    if (!w) return LibraryDir() + name + (kind == L"video" ? L".jpg" : L"");
    // Hecha a medida: lleva en el nombre el tamaño, el encuadre y el color para saber si sigue valiendo.
    auto l = LookOf(id); wchar_t c2[40] = L""; if (l.any()) swprintf_s(c2, L"c%02x%02x%02x%02x", l.light + 100, l.contrast + 100, l.color + 100, l.hue + 100); WIN32_FILE_ATTRIBUTE_DATA a{}; if (GetFileAttributesExW(TouchPath(id).c_str(), GetFileExInfoStandard, &a)) swprintf_s(c2 + wcslen(c2), 40 - wcslen(c2), L"r%08x", a.ftLastWriteTime.dwLowDateTime ^ a.nFileSizeLow);
    return LibraryDir() + (kind == L"escena" ? std::wstring(L"_") + c2 : L"_v" + std::to_wstring(fit) + c2 + L"_") + name + L"_" + std::to_wstring(w) + L"x" + std::to_wstring(h) + L".jpg";
}

bool Spanish() {
    static bool es = [] {
        wchar_t v[8]; if (GetEnvironmentVariableW(L"FONDO_IDIOMA", v, 8)) return v[0] == L'e' && v[1] == L's';
        int l = PRIMARYLANGID(GetUserDefaultUILanguage()); return l == LANG_SPANISH || l == LANG_CATALAN || l == LANG_GALICIAN || l == LANG_BASQUE;
    }();
    return es;
}

static std::wstring Usual(const std::wstring& id) {      // el nombre que tiene si no se le ha puesto otro
    if (id == L"original") return Tr(L"Tu fondo de siempre", L"Your usual wallpaper");
    for (auto& s : Scenes()) if (id == std::wstring(L"escena:") + s.id) return Tr(s.es, s.en);
    auto n = id.substr(id.find(L':') + 1); if (id.rfind(L"imagen:", 0) == 0) if (auto d = n.find_last_of(L'.'); d != n.npos) n.resize(d);
    return n;
}
std::wstring TitleOf(const std::wstring& id) { auto t = CfgIn(L"nombres", id); return t.empty() ? Usual(id) : t; }
// Una sola pasada por la carpeta y una sola lectura de los nombres: con cientos de fondos, preguntar por cada uno tardaba un segundo.
std::vector<LibItem> Library() {
    std::vector<LibItem> r; std::set<std::wstring> seen, videos; auto names = CfgAll(L"nombres"); auto add = [&](const std::wstring& id) { auto k = Low(id); if (!seen.insert(k).second) return; auto t = names.find(k); r.push_back({id, t != names.end() && !t->second.empty() ? t->second : Usual(id)}); };
    add(L"original"); for (auto& s : Scenes()) add(std::wstring(L"escena:") + s.id);
    std::vector<std::pair<std::wstring, std::wstring>> files; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileExW((LibraryDir() + L"*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); if (h == INVALID_HANDLE_VALUE) return r;
    do { std::wstring s = f.cFileName; auto d = s.find_last_of(L'.'); if (d == s.npos || !d || s[0] == L'_' || s[0] == L'.') continue; auto n = s.substr(0, d), e = Low(s.substr(d)); if (e == L".parcial") continue; if (n.size() > 7 && Low(n.substr(n.size() - 7)) == L".ligero") n.resize(n.size() - 7); files.push_back({n, s}); for (auto v : kVideos) if (e == v) { videos.insert(Low(n)); break; } } while (FindNextFileW(h, &f));
    FindClose(h);
    for (auto& [n, s] : files) {
        auto e = Low(s.substr(s.find_last_of(L'.'))); if (e == L".crea") { add(L"creado:" + n); continue; }
        if (videos.count(Low(n))) add(L"video:" + n); else if (e == L".jpg" || e == L".jpeg" || e == L".png" || e == L".bmp") add(L"imagen:" + s);
    }
    return r;
}

bool Reserved(const std::wstring& name) { auto n = Low(name.substr(0, name.find(L'.'))); while (!n.empty() && n.back() == L' ') n.pop_back(); for (auto r : {L"con", L"prn", L"aux", L"nul", L"conin$", L"conout$"}) if (n == r) return true; return n.size() == 4 && (!n.rfind(L"com", 0) || !n.rfind(L"lpt", 0)) && wcschr(L"0123456789¹²³", n[3]); }
std::string Utf8(const std::wstring& s) { std::string r(WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), (int)r.size(), nullptr, nullptr); return r; }
std::wstring Wide(const std::string& s) { std::wstring r(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), (int)r.size()); return r; }

// Cambia un programa por otro. El nuevo se copia al lado, se vuelca al disco y se comprueba antes de tocar nada: un corte de luz deja uno de los dos, y entero.
// Uno en marcha no se puede borrar, pero sí apartar: queda en «old». Si no sale bien, el de antes vuelve a su sitio y GetLastError dice por qué.
bool PutProgram(const std::wstring& from, const std::wstring& to, const std::wstring& old) {
    auto half = to + L".nuevo"; WIN32_FILE_ATTRIBUTE_DATA a{}; LARGE_INTEGER z{}; SetFileAttributesW(half.c_str(), FILE_ATTRIBUTE_NORMAL); bool ok = GetFileAttributesExW(from.c_str(), GetFileExInfoStandard, &a) && CopyFileW(from.c_str(), half.c_str(), FALSE) && SetFileAttributesW(half.c_str(), FILE_ATTRIBUTE_NORMAL);      // uno de solo lectura no se dejaría volcar ahora ni cambiar la próxima vez
    DWORD why = ok ? 0 : GetLastError(); auto held = [&] { why = GetLastError(); return why == ERROR_SHARING_VIOLATION || why == ERROR_ACCESS_DENIED; };
    for (int k = 0; ok; k++) { HANDLE h = CreateFileW(half.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) { if (held() && k < 25) { Sleep(200); continue; } ok = false; break; } ok = FlushFileBuffers(h) && GetFileSizeEx(h, &z); if (!ok) why = GetLastError(); else if (z.HighPart != (LONG)a.nFileSizeHigh || z.LowPart != a.nFileSizeLow) { ok = false; why = ERROR_FILE_CORRUPT; } CloseHandle(h); break; }      // el antivirus mira cada programa recién copiado
    bool had = ok && Exists(to); if (had && !MoveFileExW(to.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) { why = GetLastError(); ok = had = false; }
    for (int k = 0; ok && !MoveFileExW(half.c_str(), to.c_str(), 0); k++) if (held() && k < 25) Sleep(200); else ok = false;
    if (!ok) { DeleteFileW(half.c_str()); if (had) MoveFileExW(old.c_str(), to.c_str(), 0); SetLastError(why); } return ok;
}
HANDLE Launch(const std::wstring& args, DWORD flags) {
    std::wstring cmd = L"\"" + ExePath() + L"\" " + args; STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{}; wchar_t dir[MAX_PATH]; bool sys = GetSystemDirectoryW(dir, MAX_PATH) != 0;      // sin heredar la carpeta de trabajo: la tendría cogida mientras siga en marcha
    if (!CreateProcessW(ExePath().c_str(), cmd.data(), nullptr, nullptr, FALSE, flags, nullptr, sys ? dir : nullptr, &si, &pi)) return nullptr;
    CloseHandle(pi.hThread); return pi.hProcess;
}

std::vector<Monitor> Monitors() {
    std::vector<Monitor> v; wchar_t sim[512];
    if (GetEnvironmentVariableW(L"FONDO_PANTALLAS", sim, 512)) {
        int x, y, w, h, hz, n = 0; for (wchar_t* c, *t = wcstok_s(sim, L";", &c); t; t = wcstok_s(nullptr, L";", &c), n++)
            if (swscanf_s(t, L"%d,%d,%d,%d,%d", &x, &y, &w, &h, &hz) == 5) v.push_back({L"sim" + std::to_wstring(n), L"", {x, y, x + w, y + h}, {x, y, x + w, y + h}, double(hz), n == 0});
    } else EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM lp) -> BOOL {
        MONITORINFOEXW mi{}; mi.cbSize = sizeof mi; if (!GetMonitorInfoW(m, &mi)) return TRUE;
        DISPLAY_DEVICEW d{sizeof d}; EnumDisplayDevicesW(mi.szDevice, 0, &d, EDD_GET_DEVICE_INTERFACE_NAME);
        DEVMODEW dm{}; dm.dmSize = sizeof dm; EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm);
        UINT k = 2166136261u; for (auto c = d.DeviceID; *c; c++) k = (k ^ *c) * 16777619u; wchar_t key[16]; swprintf_s(key, L"%08x", k);
        ((std::vector<Monitor>*)lp)->push_back({key, d.DeviceID, mi.rcMonitor, mi.rcWork, dm.dmDisplayFrequency > 1 ? double(dm.dmDisplayFrequency) : 60., (mi.dwFlags & MONITORINFOF_PRIMARY) != 0}); return TRUE;
    }, (LPARAM)&v);
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.rc.left != b.rc.left ? a.rc.left < b.rc.left : a.rc.top < b.rc.top; });
    if (v.size() > 30) v.resize(30);      // un bit por pantalla
    return v;
}
RECT Bounds(const std::vector<Monitor>& m) { RECT r{}; for (auto& i : m) UnionRect(&r, &r, &i.rc); return r; }
int Layout() { return std::clamp(CfgInt(L"pantallas", LAY_SAME), 0, 2); }
std::wstring WallpaperFor(const Monitor& m) {
    auto id = Layout() == LAY_EACH ? CfgGet((L"pantalla_" + m.key).c_str(), L"") : L""; if (id.empty()) id = CfgGet(L"actual", L"original");
    return id.empty() ? L"original" : id;
}
std::wstring ScreensMark() {
    std::wstring r = L"4;" + std::to_wstring(Layout()); for (auto& m : Monitors()) r += L";" + m.key + L"," + std::to_wstring(m.rc.left) + L"," + std::to_wstring(m.rc.top) + L"," + std::to_wstring(m.rc.right) + L"," + std::to_wstring(m.rc.bottom);
    return r;
}
ULONGLONG Minutes() { FILETIME f; GetSystemTimeAsFileTime(&f); return ((ULONGLONG(f.dwHighDateTime) << 32) | f.dwLowDateTime) / 600000000; }
ScreenOpts OptionsOf(const Monitor& m) {
    auto num = [&](const wchar_t* k, int def) { return CfgInt((std::wstring(k) + m.key).c_str(), def); };
    int fps = num(L"fps_", 0); if (!fps) fps = CfgInt(L"fps", 30);
    return {num(L"quieta_", 0) != 0, std::clamp(fps, 10, 60), std::clamp(num(L"ritmo_", 100), 25, 400), std::clamp(num(L"encuadre_", 0), 0, 5), std::clamp(num(L"desfase_", 0), 0, 300) / 10.};
}
int TopFps() { int top = 10; for (auto& m : Monitors()) top = std::max(top, OptionsOf(m).fps); return top; }
void DropFitted(const std::wstring& name) {
    for (auto head : {L"_v*_", L"_c*_", L"_r*_"}) {
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((LibraryDir() + head + name + L"_*x*.jpg").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue;
        do DeleteFileW((LibraryDir() + f.cFileName).c_str()); while (FindNextFileW(h, &f)); FindClose(h);
    }
}

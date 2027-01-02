// Todo lo que sale a internet: enlaces de vídeo y galería compartida. Solo por https y solo cuando el usuario lo pide.
// La galería no manda direcciones, solo identificadores: las rutas se construyen aquí, siempre dentro de su repositorio,
// y cada archivo se comprueba con su huella SHA-256 antes de tocar la biblioteca. El único programa que se descarga es el
// ayudante para vídeos de internet (yt-dlp y Deno), solo si el usuario lo acepta y siempre de la página oficial de cada uno.
#include "comunidad.h"
#include "dentro.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <algorithm>
#include <cwctype>

static const wchar_t kRepo[] = L"calviciemaster52/Light-Wallpapers-Galeria", kTag[] = L"fondos";
static const ULONGLONG kMaxFile = 300ull << 20, kMaxUp = kGive, kMaxSong = 10ull << 20;      // lo que se admite al bajar; lo que se puede subir
static const wchar_t kCloud[] = L"galeria.light-wallpapers.workers.dev";      // el servidor de cuentas: su dirección está solo aquí

// Para probar sin internet: FONDO_GALERIA=http://127.0.0.1:puerto y, para el servidor de cuentas, FONDO_SERVIDOR. No admiten ninguna otra dirección.
static std::wstring Near(const wchar_t* name) { wchar_t b[64] = L""; GetEnvironmentVariableW(name, b, 64); std::wstring s = b; return s.rfind(L"http://127.0.0.1:", 0) == 0 && s.size() > 17 && s.find_first_not_of(L"0123456789", 17) == s.npos ? s : L""; }
static std::wstring Local() { return Near(L"FONDO_GALERIA"); }
static std::wstring Raw(const std::wstring& path) { auto l = Local(); return l.empty() ? L"https://raw.githubusercontent.com/" + std::wstring(kRepo) + L"/main/" + path : l + L"/" + path; }
static std::wstring Asset(const std::wstring& file) { auto l = Local(); return l.empty() ? L"https://github.com/" + std::wstring(kRepo) + L"/releases/download/" + kTag + L"/" + file : l + L"/fondos/" + file; }
static std::wstring Cloud(const std::wstring& path) { auto l = Near(L"FONDO_SERVIDOR"); return l.empty() ? Local().empty() ? L"https://" + std::wstring(kCloud) + path : L"" : l + path; }      // en una prueba de la galería, nunca el servidor de verdad

using Sink = std::function<bool(const BYTE*, DWORD, ULONGLONG)>;
struct Reply { DWORD status = 0; std::wstring type; ULONGLONG size = 0; };
// call: una petición al servidor de cuentas, con su sesión, sin seguir redirecciones (la sesión no puede acabar en otro sitio) y leyendo también lo que contesta cuando falla.
// Descarga por trozos. trusted: el servidor final tiene que ser GitHub, también después de una redirección.
static bool Get(const std::wstring& url, ULONGLONG max, bool trusted, HANDLE cancel, Reply& r, const std::function<bool(const Reply&)>& accept, const Sink& sink, ULONGLONG from = 0, const Call* call = nullptr) {      // from: seguir una descarga cortada
    URL_COMPONENTS u{sizeof u}; wchar_t host[256], path[4096]; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 4096; if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return false;
    bool secure = u.nScheme == INTERNET_SCHEME_HTTPS; auto near_ = Near(call ? L"FONDO_SERVIDOR" : L"FONDO_GALERIA"); if (!secure && (near_.empty() || url.rfind(near_ + L"/", 0) != 0)) return false;
    struct Handle { HINTERNET h = nullptr; HANDLE watch = nullptr; ~Handle() { if (watch) UnregisterWaitEx(watch, INVALID_HANDLE_VALUE); if (auto x = InterlockedExchangePointer(&h, nullptr)) WinHttpCloseHandle(x); } } s, c, q;
    s.h = WinHttpOpen(L"LightWallpapers", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0); if (!s.h) return false; int wait = call ? call->seconds * 1000 : 0; WinHttpSetTimeouts(s.h, 8000, 8000, std::max(15000, wait), std::max(20000, wait));
    DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3; if (!WinHttpSetOption(s.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls)) { tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2; WinHttpSetOption(s.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls); }
    c.h = WinHttpConnect(s.h, host, u.nPort, 0); q.h = c.h ? WinHttpOpenRequest(c.h, call ? call->verb : L"GET", path, nullptr, nullptr, nullptr, secure ? WINHTTP_FLAG_SECURE : 0) : nullptr; if (!q.h) return false;
    // Al cancelar se cierra la petición desde fuera: así no hay que esperar a que un servidor lento conteste.
    if (cancel) RegisterWaitForSingleObject(&q.watch, cancel, [](void* p, BOOLEAN) { if (auto x = InterlockedExchangePointer(&((Handle*)p)->h, nullptr)) WinHttpCloseHandle(x); }, &q, INFINITE, WT_EXECUTEONLYONCE);
    DWORD no = WINHTTP_DISABLE_COOKIES | (call ? WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_KEEP_ALIVE : 0); WinHttpSetOption(q.h, WINHTTP_OPTION_DISABLE_FEATURE, &no, sizeof no);
    auto part = L"Range: bytes=" + std::to_wstring(from) + L"-"; if (from && !WinHttpAddRequestHeaders(q.h, part.c_str(), (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD)) return false;
    if (call) { std::wstring h; if (!call->token.empty()) h += L"Authorization: Bearer " + Wide(call->token) + L"\r\n"; if (call->type) h += L"Content-Type: " + std::wstring(call->type) + L"\r\n"; bool put = h.empty() || WinHttpAddRequestHeaders(q.h, h.c_str(), (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD); SecureZeroMemory(h.data(), h.size() * 2); if (!put) return false; }
    if (!WinHttpSendRequest(q.h, nullptr, 0, call ? (void*)call->body : nullptr, call ? call->size : 0, call ? call->size : 0, 0) || !WinHttpReceiveResponse(q.h, nullptr)) return false;
    DWORD n = sizeof r.status; WinHttpQueryHeaders(q.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &r.status, &n, nullptr); if (call && !from ? r.status >= 300 && r.status < 400 : r.status != (from ? 206u : 200u)) return false;
    if (trusted && secure) {      // ¿dónde hemos acabado?
        wchar_t end[8192]; n = sizeof end; if (!WinHttpQueryOption(q.h, WINHTTP_OPTION_URL, end, &n)) return false; URL_COMPONENTS e{sizeof e}; wchar_t h[256]; e.lpszHostName = h; e.dwHostNameLength = 256; if (!WinHttpCrackUrl(end, 0, 0, &e) || e.nScheme != INTERNET_SCHEME_HTTPS) return false;
        std::wstring w = h; auto ends = [&](const std::wstring& t) { return w.size() >= t.size() && !_wcsicmp(w.c_str() + w.size() - t.size(), t.c_str()); }; if (_wcsicmp(h, L"github.com") && _wcsicmp(h, L"api.github.com") && !ends(L".githubusercontent.com")) return false;
    }
    wchar_t b[256]; n = sizeof b; if (WinHttpQueryHeaders(q.h, WINHTTP_QUERY_CONTENT_TYPE, nullptr, b, &n, nullptr)) r.type = b; n = sizeof b; if (WinHttpQueryHeaders(q.h, WINHTTP_QUERY_CONTENT_LENGTH, nullptr, b, &n, nullptr)) r.size = _wcstoui64(b, nullptr, 10);
    if (r.size > max || (accept && !accept(r))) return false; std::vector<BYTE> buf(65536); ULONGLONG got = 0;
    for (;;) { if (cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0) return false; if (!WinHttpReadData(q.h, buf.data(), (DWORD)buf.size(), &n)) return false; if (!n) break; if ((got += n) + from > max || !sink(buf.data(), n, got)) return false; }
    return !r.size || got == r.size;
}

struct Hash {
    BCRYPT_HASH_HANDLE h = nullptr; Hash() { BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &h, nullptr, 0, nullptr, 0, 0); } ~Hash() { if (h) BCryptDestroyHash(h); }
    void Add(const BYTE* p, DWORD n) { BCryptHashData(h, (PUCHAR)p, n, 0); }
    std::string Hex() { BYTE d[32]; std::string s; if (BCryptFinishHash(h, d, 32, 0)) return s; for (auto b : d) { s += "0123456789abcdef"[b >> 4]; s += "0123456789abcdef"[b & 15]; } return s; }
};
static ULONGLONG SizeOf(const std::wstring& p) { WIN32_FILE_ATTRIBUTE_DATA a; return GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a) ? (ULONGLONG(a.nFileSizeHigh) << 32) | a.nFileSizeLow : 0; }
static std::string HashOf(const std::wstring& p) {
    Hash h; HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return ""; std::vector<BYTE> b(1 << 16); DWORD n;
    while (ReadFile(f, b.data(), (DWORD)b.size(), &n, nullptr) && n) h.Add(b.data(), n); CloseHandle(f); return h.Hex();
}
// A disco, comprobando tamaño y huella. Si algo no cuadra no queda nada. Con size a cero el tamaño no se sabe de antemano.
static bool Fetch(const std::wstring& url, const std::wstring& to, ULONGLONG size, const std::string& sha, ProgressFn fn, void* ctx, HANDLE cancel, const Call* call = nullptr, ULONGLONG max = 200 << 20) {
    HANDLE f = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false; Hash h; ULONGLONG got = 0; Reply r; bool full = false;      // full: no cabe en el disco. Seguir dejaría un hueco en el archivo con la huella bien, y bajaría otra vez para nada
    bool ok = false;      // si se corta la conexión, sigue por donde iba en vez de empezar otra vez
    for (int k = 0; k < 6 && !ok; k++) {
        if (k) { if (full || !got || !size || got >= size || (cancel && WaitForSingleObject(cancel, 800 * k) == WAIT_OBJECT_0)) break; if (!cancel) Sleep(800 * k); Log(L"Descarga cortada en %llu de %llu: se sigue desde ahí", got, size); }
        ULONGLONG base = got; r = {}; ok = Get(url, size ? size : max, !call, cancel, r, [&](const Reply& a) { return a.status == (base ? 206u : 200u); }, [&](const BYTE* p, DWORD n, ULONGLONG all) { DWORD w = 0; if (!WriteFile(f, p, n, &w, nullptr) || w != n) { full = true; return false; } h.Add(p, n); got = base + all; if (auto of = size ? size : r.size; fn && of) fn(int(got * 100 / of), ctx); return true; }, base, call);
    }
    CloseHandle(f); ok = ok && got && (!size || got == size) && (sha.empty() || h.Hex() == sha); if (!ok) DeleteFileW(to.c_str()); return ok;
}

// ---------- Carpeta temporal ----------
static std::wstring TempRoot() { return DataDir() + L"temporal\\"; }
std::wstring NewTemp() { CreateDirectoryW(TempRoot().c_str(), nullptr); auto d = TempRoot() + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"\\"; return CreateDirectoryW(d.c_str(), nullptr) ? d : L""; }
void DropTemp(const std::wstring& file) {      // solo borra dentro de la carpeta temporal propia
    if (file.rfind(TempRoot(), 0) != 0 || file.size() <= TempRoot().size()) return; auto d = file.substr(0, file.find(L'\\', TempRoot().size()) + 1); if (d.size() <= TempRoot().size()) return;
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW((d + f.cFileName).c_str()); while (FindNextFileW(h, &f)); FindClose(h); }
    if (auto in = d + L"fondos", all = in + L"\\*"; !(GetFileAttributesW(in.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) && (h = FindFirstFileW(all.c_str(), &f)) != INVALID_HANDLE_VALUE) { do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW((in + L"\\" + f.cFileName).c_str()); while (FindNextFileW(h, &f)); FindClose(h); RemoveDirectoryW(in.c_str()); }      // lo que se trae de la nube
    RemoveDirectoryW(d.c_str()); RemoveDirectoryW(TempRoot().c_str());
}
void SweepTemp() {
    std::vector<std::wstring> v; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((TempRoot() + L"*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && f.cFileName[0] != L'.') v.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); for (auto& d : v) DropTemp(TempRoot() + d + L"\\x");
}
static std::wstring FileName(std::wstring s) { for (auto& c : s) if (c < 32 || wcschr(L"<>:\"/\\|?*.%", c)) c = L' '; while (!s.empty() && s.back() == L' ') s.pop_back(); return s.empty() ? L"Fondo" : Reserved(s) ? s + L" 1" : s.substr(0, 60); }

// ---------- Ponerse al día ----------
// Solo cuando el usuario lo pide. El archivo sale de la página oficial del programa y su huella, de la ficha de esa versión en GitHub.
static const wchar_t kHome[] = L"calviciemaster52/Light-Wallpapers", kFile[] = L"LightWallpapers.exe";
std::wstring RulesPage() { return L"https://github.com/" + std::wstring(kHome) + L"/blob/main/PRIVACIDAD.md"; }
static std::wstring OldExe() { return BaseDir() + L"LightWallpapers.anterior.exe"; }
static std::wstring BadExe() { return BaseDir() + L"LightWallpapers.fallida.exe"; }
void DropOld_() { for (auto& f : {OldExe(), BadExe()}) if (Exists(f)) DeleteFileW(f.c_str()); }
bool UndoUpdate() {
    if (!Exists(OldExe()) || !MoveFileExW(ExePath().c_str(), BadExe().c_str(), MOVEFILE_REPLACE_EXISTING)) return false; bool ok = MoveFileExW(OldExe().c_str(), ExePath().c_str(), 0) != 0; if (!ok) MoveFileExW(BadExe().c_str(), ExePath().c_str(), 0); else DeleteFileW(BadExe().c_str()); return ok;
}
bool Newer(const std::wstring& a, const wchar_t* b) { int x[2]{}, y[2]{}; swscanf_s(a.c_str(), L"%d.%d", &x[0], &x[1]); swscanf_s(b, L"%d.%d", &y[0], &y[1]); return x[0] != y[0] ? x[0] > y[0] : x[1] > y[1]; }      // 6.10 va después de 6.9
// Se pregunta a la propia publicación de GitHub, así que nadie tiene que apuntar el número en otro sitio. Cada seis horas como mucho.
static std::wstring Turn() { return std::to_wstring(Minutes() / 360); }
bool NewsDue() { return !Trial() && (CfgInt(L"avisar", 1) || CfgInt(L"al_dia", 0)) && CfgGet(L"mirado", L"") != Turn(); }
static bool ByItself(const std::wstring& v);
int LookNew(bool tell) {
    auto l = Local(); std::string t, c; Reply r; if (!Get(l.empty() ? L"https://api.github.com/repos/" + std::wstring(kHome) + L"/releases/latest" : l + L"/version.json", 4 << 20, true, nullptr, r, nullptr, [&](const BYTE* p, DWORD n, ULONGLONG) { t.append((const char*)p, n); return true; })) return 1;
    for (char k : t) if (k != ' ') c += k; static const std::string tag = "\"tag_name\":\"v"; auto at = c.find(tag); if (at == c.npos) return 1; at += tag.size(); auto v = c.substr(at, c.find('"', at) - at); if (v.empty() || v.size() > 8 || v.find_first_not_of("0123456789.") != v.npos) return 1;
    auto w = Wide(v); CfgSet(L"mirado", Turn()); CfgSet(L"nueva", w); if (!Newer(w) || (tell && ByItself(w)) || !CfgInt(L"avisar", 1) || CfgGet(L"avisada", L"") == w) return 0;
    CfgSet(L"avisada", w); if (HWND h = tell ? FindWindowW(HOST_CLASS, nullptr) : nullptr) PostMessageW(h, WMA_NEWS, 0, 0); return 0;
}
static bool Busy_() { return OpenWindow_(PANEL_CLASS) || OpenWindow_(CREATOR_CLASS); }
int GetUpdate(const std::wstring& v, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& moved, bool alone) {
    auto gone = [&](int why) { if (cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0) return int(UP_STOPPED); Log(L"Actualizar: no se ha podido poner la %s (motivo %d)", v.c_str(), why); return why; };
    if (v.empty() || v.size() > 8 || v.find_first_not_of(L"0123456789.") != v.npos) return gone(UP_BAD); auto l = Local(); std::string t, c; bool told = false; if (fn) fn(STEP_DOWNLOAD, ctx);
    for (int k = 0; k < 3 && !told; k++) {      // una wifi que se acaba de despertar falla a la primera
        if (k && (cancel ? WaitForSingleObject(cancel, 1500 * k) == WAIT_OBJECT_0 : (Sleep(1500 * k), false))) break; t.clear(); Reply r;
        told = Get(l.empty() ? L"https://api.github.com/repos/" + std::wstring(kHome) + L"/releases/tags/v" + v : l + L"/version.json", 4 << 20, true, cancel, r, nullptr, [&](const BYTE* p, DWORD n, ULONGLONG) { t.append((const char*)p, n); return true; });
    } if (!told) return gone(UP_NET);
    for (size_t k = 0; k < t.size(); k++) if (t[k] != ' ' || !k || t[k - 1] != ':') c += t[k]; auto at = c.find("\"name\":\"" + Utf8(kFile) + "\""); if (at == c.npos) return gone(UP_BAD);
    auto z = c.find("\"size\":", at), d = c.find("\"digest\":\"sha256:", at); if (z == c.npos || d == c.npos || d + 82 > c.size()) return gone(UP_BAD); ULONGLONG size = _strtoui64(c.c_str() + z + 7, nullptr, 10); auto sha = c.substr(d + 17, 64); if (!size || size > 60 << 20 || sha.find_first_not_of("0123456789abcdef") != sha.npos) return gone(UP_BAD);
    if (ULARGE_INTEGER room{}; GetDiskFreeSpaceExW(DataDir().c_str(), &room, nullptr, nullptr) && room.QuadPart < size * 3) return gone(UP_SPACE);
    auto dir = NewTemp(), got = dir + kFile, to = ExePath(); if (dir.empty()) return gone(UP_PLACE); bool whole = false; int why = UP_OK;
    if (!Fetch(l.empty() ? L"https://github.com/" + std::wstring(kHome) + L"/releases/download/v" + v + L"/" + kFile : l + L"/" + kFile, got, size, sha, [](int p, void* x) { auto& q = *(std::pair<bool*, std::pair<ProgressFn, void*>>*)x; if (p >= 100) *q.first = true; if (q.second.first) q.second.first(p, q.second.second); }, std::make_unique<std::pair<bool*, std::pair<ProgressFn, void*>>>(&whole, std::pair{fn, ctx}).get(), cancel)) why = whole ? UP_BAD : UP_NET;      // entero pero con otra huella no es la conexión
    if (!why && SignOn()) { static const std::string tag = "lw-firma:"; auto f = c.find(tag); if (!MayInstall(v, sha, f == c.npos ? "" : c.substr(f + tag.size(), 128), alone)) why = UP_SIGN; }      // la firma va escondida en las notas de la versión: así se publica un solo archivo
    if (!why) { DWORD no = 0, n = GetFileVersionInfoSizeW(got.c_str(), &no); std::vector<BYTE> b(n + 1); VS_FIXEDFILEINFO* f = nullptr; UINT m = 0; if (!n || !GetFileVersionInfoW(got.c_str(), 0, n, b.data()) || !VerQueryValueW(b.data(), L"\\", (void**)&f, &m) || !f || std::to_wstring(HIWORD(f->dwFileVersionMS)) + L"." + std::to_wstring(LOWORD(f->dwFileVersionMS)) != v) why = UP_BAD; }      // que sea de verdad la que se esperaba
    if (!why && ((cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0) || (alone && Busy_()))) why = UP_STOPPED;
    if (!why) { DropOld_(); if (!PutProgram(got, to, OldExe())) { auto e = GetLastError(); Log(L"Actualizar: no se pudo poner la versión nueva, error %lu", e); if (e == ERROR_ACCESS_DENIED && !alone && !Installed()) { moved = got; return UP_MOVED; } why = UP_PLACE; } }
    DropTemp(dir + L"x"); return why == UP_STOPPED ? why : why ? gone(why) : UP_OK;
}
// Sola: solo si así se ha pedido, sin ninguna ventana del programa abierta y con la firma del autor. Si la nueva no arranca, vuelve la de antes y no se insiste.
static bool ByItself(const std::wstring& v) {
#ifdef PRIVADO
    return false;      // esa copia lleva cosas que la publicada no tiene
#endif
    std::wstring no; if (!CfgInt(L"al_dia", 0) || CfgGet(L"fallida", L"") == v || Busy_() || GetUpdate(v, nullptr, nullptr, nullptr, no, true) != UP_OK) return false;
    CfgSet(L"recien", APP_VERSION); DWORD code = 1; if (HANDLE h = Launch(L"--actualizado callado")) { if (WaitForSingleObject(h, 60000) == WAIT_OBJECT_0) GetExitCodeProcess(h, &code); else { TerminateProcess(h, 1); WaitForSingleObject(h, 3000); } CloseHandle(h); } if (!code) return true;
    Log(L"Actualizar: la %s no ha arrancado (0x%08lX)", v.c_str(), code); UndoUpdate(); CfgSet(L"recien", L""); CfgSet(L"fallida", v); if (!FindWindowW(HOST_CLASS, nullptr)) if (HANDLE h = Launch(L"--silencio")) CloseHandle(h); return false;
}

int RunSigned(const std::wstring& file, const std::wstring& signature, const std::wstring& version, const std::wstring& key) {
    std::string s; HANDLE f = CreateFileW(signature.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return 2; char b[400]; DWORD n = 0; if (ReadFile(f, b, sizeof b, &n, nullptr)) s.assign(b, n); CloseHandle(f);
    return s.empty() ? 2 : SignedBy(Utf8(key), version, HashOf(file), s) ? 0 : 1;
}

// ---------- Enlaces ----------
static bool Halted(HANDLE cancel) { return cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0; }
// La primera huella de un texto publicado; con «name», la de la línea que acaba en ese nombre.
static std::string FirstSha(const std::string& t, const std::string& name) {
    for (size_t i = 0; i < t.size();) { auto e = std::min(t.find('\n', i), t.size()); auto l = t.substr(i, e - i); i = e + 1; while (!l.empty() && isspace((unsigned char)l.back())) l.pop_back(); if (!name.empty() && (l.size() <= name.size() || l.compare(l.size() - name.size(), name.size(), name) || !strchr(" *", l[l.size() - name.size() - 1]))) continue;
        for (size_t k = 0, n = 0; k <= l.size(); k++) { if (k < l.size() && isxdigit((unsigned char)l[k])) { n++; continue; } if (n == 64) { auto s = l.substr(k - 64, 64); for (auto& c : s) c = (char)tolower(c); return s; } n = 0; } }
    return "";
}
// yt-dlp y, si no está ya en el PC, Deno, que YouTube necesita. Se dejan en una carpeta propia: no se instala nada en Windows.
bool GetHelper(ProgressFn fn, void* ctx, HANDLE cancel) {
    auto dir = ToolDir(); CreateDirectoryW(dir.c_str(), nullptr);
    auto bring = [&](const std::wstring& url, const wchar_t* sums, const std::wstring& file, const char* name) {
        for (int k = 0; k < 2 && !Halted(cancel); k++) {      // dos intentos: justo al salir una versión, huella y archivo pueden no ser de la misma
            std::string t; Reply r; if (!Get(url + sums, 1 << 20, true, cancel, r, nullptr, [&](const BYTE* p, DWORD n, ULONGLONG) { t.append((const char*)p, n); return true; })) continue; auto sha = FirstSha(t, name); if (sha.empty()) continue;
            if (Fetch(url + file, dir + file + L".nuevo", 0, sha, fn, ctx, cancel)) return MoveFileExW((dir + file + L".nuevo").c_str(), (dir + file).c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
        }
        return false;
    };
    if (fn) fn(STEP_HELPER, ctx);
    if (!bring(L"https://github.com/yt-dlp/yt-dlp/releases/latest/download/", L"SHA2-256SUMS", L"yt-dlp.exe", "yt-dlp.exe")) return false;
    if (!Tool(L"deno.exe").empty()) return true;
    const std::wstring zip = L"deno-x86_64-pc-windows-msvc.zip"; if (fn) fn(STEP_HELPER, ctx);
    if (!bring(L"https://github.com/denoland/deno/releases/latest/download/", (zip + L".sha256sum").c_str(), zip, "")) return !Halted(cancel);      // sin él funcionan las demás páginas
    wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); Run(std::wstring(sys) + L"\\tar.exe", L"-xf \"" + dir + zip + L"\" -C \"" + dir.substr(0, dir.size() - 1) + L"\" deno.exe", cancel, [](const std::string&) {}); DeleteFileW((dir + zip).c_str()); return !Halted(cancel);
}
static bool OldHelper(int days = 3) {      // el nuestro y con más de tres días: las páginas cambian a menudo y suele bastar con ponerlo al día
    WIN32_FILE_ATTRIBUTE_DATA a; FILETIME n; GetSystemTimeAsFileTime(&n); auto v = [](FILETIME f) { return (ULONGLONG(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return GetFileAttributesExW((ToolDir() + L"yt-dlp.exe").c_str(), GetFileExInfoStandard, &a) && v(n) - v(a.ftCreationTime) > ULONGLONG(days) * 864000000000 && v(n) - v(a.ftLastWriteTime) > ULONGLONG(days) * 864000000000;
}
// El motivo de verdad, en palabras normales. «again» si puede arreglarse con un ayudante más nuevo.
static std::wstring Why(const std::string& log, bool& again) {
    auto has = [&](std::initializer_list<const char*> all) { return std::any_of(all.begin(), all.end(), [&](auto k) { return log.find(k) != log.npos; }); }; again = false;
    if (has({"429", "not a bot", "rate-limit", "Too Many Requests"})) return Tr(L"Esa página está limitando las descargas desde tu conexión. No es culpa del vídeo: suele quitarse solo en unas horas.", L"That site is limiting downloads from your connection. The video is fine: it usually clears by itself in a few hours.");
    if (has({"Private video", "private"})) return Tr(L"Ese vídeo es privado: solo lo puede ver quien tenga permiso.", L"That video is private.");
    if (has({"confirm your age", "age-restricted", "login", "log in", "Sign in", "members-only"})) return Tr(L"Ese vídeo solo se ve con una cuenta, así que no se puede traer.", L"That video needs an account, so it cannot be brought in.");
    if (has({"max-filesize"})) return Tr(L"Ese vídeo pesa más de 500 MB. Elige uno más corto.", L"That video is larger than 500 MB. Choose a shorter one.");
    if (has({"does not pass filter", "live event", "Premieres in"})) return Tr(L"Es un directo o un estreno que aún no ha terminado.", L"It is a live stream or a premiere that has not finished.");
    if (has({"DRM"})) return Tr(L"Ese vídeo está protegido contra copia.", L"That video is copy-protected.");
    if (has({"not available in your country", "geo"})) return Tr(L"Ese vídeo no está disponible en tu país.", L"That video is not available in your country.");
    if (has({"Video unavailable", "has been removed", "404"})) return Tr(L"Ese vídeo ya no existe o la dirección está incompleta.", L"That video no longer exists or the address is incomplete.");
    if (has({"getaddrinfo", "timed out", "Connection", "Unable to connect"})) return Tr(L"No hay respuesta de esa página. Comprueba tu conexión.", L"That site is not answering. Check your connection.");
    again = true; if (has({"Unsupported URL"})) return Tr(L"No se ha encontrado ningún vídeo en esa página.", L"No video was found on that page.");
    return Tr(L"Esa página no ha dejado descargar el vídeo.", L"That site did not allow the download.");
}
// «mi%20v%C3%ADdeo» -> «mi vídeo»: el nombre de un enlace directo es el que se ve en la biblioteca.
static std::wstring Decoded(const std::wstring& s) { std::string r; for (size_t i = 0; i < s.size(); i++) if (s[i] == L'%' && i + 2 < s.size() && iswxdigit(s[i + 1]) && iswxdigit(s[i + 2])) { r += (char)wcstoul(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else r += Utf8(s.substr(i, 1)); return Wide(r); }
bool IsLink(const std::wstring& s) { return s.size() > 11 && s.size() < 2000 && s.rfind(L"https://", 0) == 0 && std::none_of(s.begin(), s.end(), [](wchar_t c) { return c <= 32 || c > 126 || c == L'"' || c == L'\\' || c == L'`' || c == L'<' || c == L'>'; }); }
std::wstring Grab(const std::wstring& url, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error) {
    auto dir = NewTemp(); if (dir.empty() || !IsLink(url)) { error = Tr(L"Ese enlace no vale. Tiene que empezar por https://", L"That link is not valid. It must start with https://"); DropTemp(dir); return L""; }
    auto path = url.substr(0, url.find_first_of(L"?#")); auto name = path.substr(path.find_last_of(L'/') + 1), ext = name.find(L'.') == name.npos ? L"" : name.substr(name.find_last_of(L'.')); for (auto& c : ext) c = towlower(c);
    const wchar_t* known[] = {L".mp4", L".mov", L".m4v", L".mkv", L".webm", L".avi", L".wmv", L".gif", L".webp", L".jpg", L".jpeg", L".png", L".bmp", L".avif"}; bool media = std::any_of(std::begin(known), std::end(known), [&](auto e) { return ext == e; });
    // Un enlace directo a un vídeo o una imagen se descarga sin ayuda de nadie. A las páginas de vídeo conocidas ni se les pregunta:
    // cada petición de más acerca al límite que ponen por conexión.
    auto host = url.substr(8, url.find_first_of(L"/?#", 8) - 8); for (auto& c : host) c = towlower(c); bool page = false; for (std::wstring h : {L"youtube.com", L"youtu.be", L"vimeo.com", L"tiktok.com", L"instagram.com", L"x.com", L"twitter.com", L"twitch.tv", L"facebook.com", L"dailymotion.com", L"bilibili.com"}) page |= host == h || (host.size() > h.size() && host.compare(host.size() - h.size() - 1, h.npos, L"." + h) == 0);
    if (fn) fn(STEP_DOWNLOAD, ctx);
    std::wstring file; HANDLE f = INVALID_HANDLE_VALUE; Reply r; ULONGLONG kMax = 3ull << 30; DWORD bad = 0;
    bool ok = !page && Get(url.substr(0, url.find(L'#')), kMax, false, cancel, r, [&](const Reply& a) {
        bool vid = a.type.rfind(L"video/", 0) == 0, img = a.type.rfind(L"image/", 0) == 0; if (!vid && !img && !(media && a.type.rfind(L"text/", 0) != 0)) return false;
        if (!media) { ext = L"." + a.type.substr(6, a.type.find(L';') == a.type.npos ? a.type.npos : a.type.find(L';') - 6); if (ext == L".quicktime") ext = L".mov"; if (ext == L".x-matroska") ext = L".mkv"; if (std::none_of(std::begin(known), std::end(known), [&](auto e) { return ext == e; })) return false; }
        file = dir + FileName(Decoded(name.substr(0, name.find_last_of(L'.')))) + ext; f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); return f != INVALID_HANDLE_VALUE;
    }, [&](const BYTE* p, DWORD n, ULONGLONG all) { DWORD w; if (fn && r.size) fn(int(all * 100 / r.size), ctx); if (!WriteFile(f, p, n, &w, nullptr)) bad = GetLastError(); else if (w != n) bad = ERROR_DISK_FULL; return !bad; });
    if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); if (ok) return file; error = cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0 ? Tr(L"Cancelado.", L"Cancelled.") : bad == ERROR_DISK_FULL ? Tr(L"No cabe en el disco donde se guardan tus fondos. Haz sitio y prueba otra vez.", L"It doesn't fit on the disk where your wallpapers are kept. Free up some space and try again.") : Tr(L"La descarga se cortó. Prueba otra vez.", L"The download was interrupted. Try again."); DropTemp(dir + L"x"); return L""; }
    // Páginas de vídeo (YouTube y cientos más): yt-dlp, un programa libre aparte.
    auto tool = Tool(L"yt-dlp.exe"); if (tool == ToolDir() + L"yt-dlp.exe" && OldHelper(30)) GetHelper(fn, ctx, cancel); if (tool.empty()) { error = L"YTDLP"; DropTemp(dir + L"x"); return L""; }
    std::wstring env(32767, 0), user(32767, 0); env.resize(GetEnvironmentVariableW(L"PATH", env.data(), 32767)); DWORD bytes = 65534; if (env.rfind(ToolDir(), 0) != 0) { if (!RegGetValueW(HKEY_CURRENT_USER, L"Environment", L"Path", RRF_RT_REG_SZ, nullptr, user.data(), &bytes)) env += L";" + std::wstring(user.c_str()); SetEnvironmentVariableW(L"PATH", (ToolDir() + L";" + env).c_str()); }      // una sola vez: si no, crecía con cada enlace
    int H = 0; for (auto& m : Monitors()) H = std::max<int>(H, std::min(m.rc.right - m.rc.left, m.rc.bottom - m.rc.top)); std::string log; auto res = std::to_wstring(std::max(H, 720));
    // Mientras baja, el archivo acaba en .part: uno cortado a medias nunca se toma por bueno.
    // Mejor en H.264, que cualquier gráfica reproduce sin convertir nada. Si a este tamaño no lo hay, lo que haya.
    int code = 0; for (int turn = 0; turn < 2; turn++) { log.clear(); if (fn) fn(STEP_DOWNLOAD, ctx);
    code = Run(tool, L"--ignore-config --no-playlist --playlist-items 1 --no-warnings --newline --no-mtime --windows-filenames --socket-timeout 20 --retries 3 --match-filters \"!is_live\" --max-filesize 500M -S \"res:" + res + L",fps:" + std::to_wstring(TopFps()) + L",vcodec:h264\" -f \"bv[vcodec^=avc1][height>=" + res + L"]/bv/b,ba[ext=m4a]\" --progress-template \"P%(progress._percent_str)s\" -o \"" + dir + L"%(title).60B.%(ext)s\" -- \"" + url + L"\"", cancel,
        [&](const std::string& l) { if (l.rfind("P", 0) == 0 && fn) { int p = atoi(l.c_str() + 1); if (p >= 0 && p <= 100) fn(p, ctx); } else if (log.size() < 8000 && (l.rfind("ERROR", 0) == 0 || l.find("max-filesize") != l.npos || l.find("does not pass filter") != l.npos)) log += l + "\n"; }, true);
    WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((dir + L"*").c_str(), &d); if (h != INVALID_HANDLE_VALUE) { do { std::wstring s = d.cFileName; if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) MendVideo(dir + s); if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && s.find(L".m4a") == s.npos && s.find(L".part") == s.npos && s.find(L".ytdl") == s.npos) file = dir + s; } while (FindNextFileW(h, &d)); FindClose(h); }
    if (code != 99 && !file.empty() && SizeOf(file)) return file;
    bool again = false; error = code == 99 ? Tr(L"Cancelado.", L"Cancelled.") : Why(log, again); if (code == 99 || !again) break; Log(L"Enlace no descargado: %s", Wide(log.substr(0, 600)).c_str());
    if (!OldHelper() || !GetHelper(fn, ctx, cancel)) break; }
    DropTemp(dir + L"x"); return L"";
}

// ---------- Galería ----------
static std::wstring Cache() { auto d = DataDir() + L"galeria\\"; CreateDirectoryW(d.c_str(), nullptr); return d; }
static bool GoodId(const std::string& s) { return s.size() > 2 && s.size() < 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; }); }
static bool GoodSha(const std::string& s) { return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == s.npos; }
static std::wstring Clean(const std::wstring& s, size_t max) { std::wstring r; for (auto c : s) if (c >= 32 && c != 127 && !(c >= 0x200B && c <= 0x200F) && !(c >= 0x202A && c <= 0x202E) && !(c >= 0x2066 && c <= 0x2069) && c != 0xFEFF && c != 0x061C && c != 0x2028 && c != 0x2029 && !(c >= 0x80 && c < 0xA0) && r.size() < max) r += c; while (!r.empty() && r.back() == L' ') r.pop_back(); return r; }
// Una línea por fondo, separada por tabuladores. Lo que no encaje exactamente se descarta sin más.
static bool Parse(const std::string& line, Shared& s) {
    std::vector<std::string> c; size_t i = 0; for (;;) { auto e = line.find('\t', i); c.push_back(line.substr(i, e == line.npos ? e : e - i)); if (e == line.npos) break; i = e + 1; }
    if (c.size() != 16 || !GoodId(c[0]) || (c[1] != "video" && c[1] != "imagen" && c[1] != "creado") || !GoodSha(c[10]) || !GoodSha(c[12])) return false;
    s.id = Wide(c[0]); s.kind = Wide(c[1]); s.title = Clean(Wide(c[2]), 60); s.author = Clean(Wide(c[3]), 40); s.tag = Clean(Wide(c[4]), 64); s.license = Clean(Wide(c[5]), 20); s.w = atoi(c[6].c_str()); s.h = atoi(c[7].c_str()); s.seconds = atoi(c[8].c_str());
    s.bytes = _strtoui64(c[9].c_str(), nullptr, 10); s.sha = c[10]; s.thumbBytes = _strtoui64(c[11].c_str(), nullptr, 10); s.thumbSha = c[12]; s.date = Clean(Wide(c[13]), 10); s.soundBytes = _strtoui64(c[14].c_str(), nullptr, 10); s.soundSha = c[15];
    return !s.title.empty() && s.w <= 16384 && s.h <= 16384 && s.seconds <= 86400 && s.bytes && s.bytes <= kMaxFile && s.thumbBytes && s.thumbBytes < 400000 && s.soundBytes < 60000000 && (!s.soundBytes || GoodSha(s.soundSha));
}
bool GalleryIndex(std::vector<Shared>& out, std::wstring& newer) {
    std::string t; Reply r; auto file = Cache() + L"indice.tsv"; bool ok = Get(Raw(L"indice.tsv"), 2 << 20, true, nullptr, r, nullptr, [&](const BYTE* p, DWORD n, ULONGLONG) { t.append((const char*)p, n); return true; }); DWORD n;
    if (ok) { HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f != INVALID_HANDLE_VALUE) { WriteFile(f, t.data(), (DWORD)t.size(), &n, nullptr); CloseHandle(f); } }
    else { HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return r.status == 404; t.resize(std::min<DWORD>(GetFileSize(f, nullptr), 2 << 20)); ReadFile(f, t.data(), (DWORD)t.size(), &n, nullptr); CloseHandle(f); }      // sin conexión se enseña lo último que se vio
    for (size_t i = 0; i < t.size() && out.size() < 3000;) { auto e = std::min(t.find('\n', i), t.size()); auto l = t.substr(i, e - i); i = e + 1; if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.rfind("#version\t", 0) == 0) { newer = Clean(Wide(l.substr(9)), 8); continue; } Shared s; if (Parse(l, s)) out.push_back(std::move(s)); }
    std::reverse(out.begin(), out.end()); return true;      // los últimos, primero
}
// ¿Es de verdad lo que dice ser? Se recorre entero, byte a byte, antes de que lo abra Windows: las reglas están en dentro.h y son las mismas que las del servidor.
static bool Looks(const std::wstring& f, const std::wstring& kind) {
    HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr); if (h == INVALID_HANDLE_VALUE) return false; LARGE_INTEGER n{}; bool ok = false; dentro::Made m; auto what = kind == L"video" ? dentro::VIDEO : kind == L"sonido" ? dentro::SONG : kind == L"creado" ? dentro::CREATION : dentro::PICTURE;
    if (GetFileSizeEx(h, &n) && n.QuadPart > 0 && n.QuadPart <= LONGLONG(kMaxFile)) if (HANDLE map = CreateFileMappingW(h, nullptr, PAGE_READONLY, 0, 0, nullptr)) { if (auto p = MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0)) { ok = dentro::Good(p, size_t(n.QuadPart), what, m); UnmapViewOfFile(p); } CloseHandle(map); }
    CloseHandle(h); return ok;
}
std::wstring GalleryThumb(const Shared& s) {
    auto to = Cache() + s.id + L"-" + Wide(s.thumbSha.substr(0, 8)) + L".jpg"; if (SizeOf(to) == s.thumbBytes) return to;      // una que se quedó a medias al cerrar la ventana se vuelve a pedir
    Call c{L"GET", L"", s.state.empty() ? "" : CloudToken()};      // lo que aún no es público solo lo ve su autor, o quien lo revisa
    return Fetch(s.net ? Cloud(L"/v1/fondos/" + s.id + L"/miniatura") : Raw(L"miniaturas/" + s.id + L".jpg"), to, s.thumbBytes, s.thumbSha, nullptr, nullptr, nullptr, s.net ? &c : nullptr) && Looks(to, L"imagen") ? to : L"";
}
static std::wstring Tail(const std::wstring& kind) { return kind == L"video" ? L".mp4" : kind == L"creado" ? L".crea" : L".jpg"; }
void GalleryCounts(std::vector<Shared>& all) {      // GitHub ya lleva la cuenta: no hace falta ningún contador propio ni saber quién descarga
    if (!Local().empty()) return; std::string t; Reply r; if (!Get(L"https://api.github.com/repos/" + std::wstring(kRepo) + L"/releases/tags/" + kTag, 16 << 20, true, nullptr, r, nullptr, [&](const BYTE* p, DWORD n, ULONGLONG) { t.append((const char*)p, n); return true; })) return;
    std::string c; for (size_t k = 0; k < t.size(); k++) if (t[k] != ' ' || !k || t[k - 1] != ':') c += t[k]; t.swap(c);
    for (auto& s : all) { auto at = t.find("\"name\":\"" + Utf8(s.id + Tail(s.kind)) + "\""); if (at == t.npos) continue; at = t.find("\"download_count\":", at); if (at != t.npos) s.used = atoi(t.c_str() + at + 17); }
}
std::wstring GalleryGet(const Shared& s, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error) {
    auto dir = NewTemp(), file = dir + FileName(s.title) + Tail(s.kind); Call c{L"GET", L"", s.state.empty() ? "" : CloudToken()}; auto call = s.net ? &c : nullptr; bool ok = !dir.empty() && Fetch(s.net ? Cloud(L"/v1/fondos/" + s.id + L"/archivo") : Asset(s.id + Tail(s.kind)), file, s.bytes, s.sha, fn, ctx, cancel, call) && Looks(file, s.kind);
    if (ok && s.soundBytes) Fetch(s.net ? Cloud(L"/v1/fondos/" + s.id + L"/sonido") : Asset(s.id + L".m4a"), dir + FileName(s.title) + L".m4a", s.soundBytes, s.soundSha, nullptr, nullptr, cancel, call); auto song = dir + FileName(s.title) + L".m4a"; if (ok && s.soundBytes && !Looks(song, L"sonido")) DeleteFileW(song.c_str()); int seen = FILM_GOOD; if (ok && s.kind == L"video") { if (fn) fn(STEP_CHECK, ctx); ok = (seen = SafeFilm(file, song, cancel)) == FILM_GOOD; } if (ok) return file;
    error = cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0 ? Tr(L"Cancelado.", L"Cancelled.") : seen == FILM_FLASH ? Tr(L"Ese vídeo tiene destellos fuertes y rápidos, que pueden hacer daño a algunas personas, así que no se ha guardado.", L"That video has strong, fast flashes that can harm some people, so it was not saved.") : Tr(L"No se pudo descargar, o el archivo no era el esperado. No se ha guardado nada.", L"It could not be downloaded, or the file was not the expected one. Nothing was saved."); DropTemp(dir + L"x"); return L"";
}

// ---------- Servidor de cuentas ----------
bool KindLooks(const std::wstring& file, const std::wstring& kind) { return Looks(file, kind); }
std::wstring KindTail(const std::wstring& kind) { return Tail(kind); } bool GoodName(const std::wstring& id) { return GoodId(Utf8(id)); } std::wstring Tidy(const std::wstring& s, size_t max) { return Clean(s, max); }
int CloudSend(const Call& c, std::string& reply, size_t max, HANDLE cancel) { Reply r; reply.clear(); bool ok = Get(Cloud(c.path), max, false, cancel, r, nullptr, [&](const BYTE* p, DWORD n, ULONGLONG) { reply.append((const char*)p, n); return true; }, 0, &c); return ok ? int(r.status) : 0; }
bool CloudFetch(const std::wstring& path, const std::wstring& to, ULONGLONG size, const std::string& sha, const std::string& token, size_t max) { Call c{L"GET", L"", token}; return Fetch(Cloud(path), to, size, sha, nullptr, nullptr, nullptr, &c, max); }
// Nada se sube tal cual: el vídeo se vuelve a comprimir, la imagen se vuelve a guardar y solo viaja lo que escribe quien comparte.
std::wstring CloudReady(const Upload& u, Shared& s, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error) {
    if (fn) fn(STEP_CLEAN, ctx); auto dir = NewTemp(), base = dir + L"x"; auto fail = [&](const wchar_t* e) { error = Halted(cancel) ? Tr(L"Cancelado.", L"Cancelled.") : e; DropTemp(base); return std::wstring(); }; if (dir.empty()) return fail(Tr(L"No hay sitio para preparar la copia.", L"No room to prepare the copy."));
    s = {}; s.title = Clean(u.title, 60); s.tag = u.tag; s.license = u.license; if (s.title.empty()) return fail(Tr(L"Ponle un título.", L"Give it a title."));
    if (!ExportClean(u.id, base, u.sound, s, fn, ctx, cancel)) return fail(s.reason == L"largo" ? Tr(L"Ese vídeo dura demasiado para subirlo. El máximo son tres minutos.", L"That video is too long to upload. The limit is three minutes.") : s.reason == L"destellos" ? Tr(L"Ese vídeo tiene destellos fuertes y rápidos, que pueden hacer daño a algunas personas, así que no se puede subir.", L"That video has strong, fast flashes that can harm some people, so it can't be uploaded.") : s.reason == L"raro" ? Tr(L"Este PC no consigue dejar ese vídeo como lo pide la galería. Prueba con otro.", L"This PC can't turn that video into what the gallery needs. Try another.") : Tr(L"No se pudo preparar una copia limpia de ese fondo.", L"A clean copy of that wallpaper could not be prepared."));
    auto ext = Tail(s.kind); if (!Looks(base + ext, s.kind) || !Looks(base + L".mini.jpg", L"imagen") || (Exists(base + L".m4a") && !Looks(base + L".m4a", L"sonido"))) return fail(Tr(L"Ese fondo no es lo que parece por dentro, así que no se sube.", L"That wallpaper is not what it seems inside, so it is not uploaded."));
    s.bytes = SizeOf(base + ext); s.sha = HashOf(base + ext); s.thumbBytes = SizeOf(base + L".mini.jpg"); s.thumbSha = HashOf(base + L".mini.jpg"); if (Exists(base + L".m4a")) { s.soundBytes = SizeOf(base + L".m4a"); s.soundSha = HashOf(base + L".m4a"); }
    if (s.bytes > kMaxUp) return fail(Tr(L"Pesa demasiado para subirlo: el máximo son 50 MB. Prueba con un vídeo más corto.", L"Too large to upload: the limit is 50 MB. Try a shorter video.")); if (s.soundBytes > kMaxSong) return fail(Tr(L"Su sonido pesa demasiado. Súbelo sin sonido.", L"Its sound is too large. Upload it without sound."));
    if (s.thumbBytes >= 400000) return fail(Tr(L"Su miniatura pesa demasiado.", L"Its thumbnail is too large.")); return base;
}

// Retirar un fondo de la casa usa GitHub CLI, donde el dueño ya ha iniciado sesión. Este programa no ve ni guarda ninguna clave de GitHub.
static thread_local HANDLE Halt = nullptr;      // la señal de parada del trabajo en marcha: vale para todas sus llamadas
static int Gh(const std::wstring& args, std::vector<std::string>* out = nullptr) { auto exe = Tool(L"gh.exe", false);      // nunca uno que esté junto al programa: podría haberlo dejado ahí cualquiera
    return exe.empty() ? -1 : Run(exe, args, Halt, [&](const std::string& l) { if (out) out->push_back(l); }); }
static const std::wstring kR = kRepo;
bool GalleryOwner() { if (!Local().empty()) return true; for (int k = 0; k < 2; k++) { std::vector<std::string> o; int r = Gh(L"api repos/" + kR + L" --jq .permissions.push", &o); if (!r) return !o.empty() && o[0] == "true"; if (r < 0) break; Sleep(1500); } return false; }      // un fallo suelto de la red no quita el permiso
static std::string Base64(const std::string& s) { DWORD n = 0; CryptBinaryToStringA((const BYTE*)s.data(), (DWORD)s.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &n); std::string r(n, 0); CryptBinaryToStringA((const BYTE*)s.data(), (DWORD)s.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, r.data(), &n); r.resize(n); return r; }
static bool Put(const std::wstring& dir, const std::wstring& path, const std::string& body, const std::string& sha, const char* why) {      // un archivo del repositorio, sin el correo real de nadie
    std::vector<std::string> me; if (Gh(L"api user --jq \"[.id,.login]|@tsv\"", &me) || me.empty() || me[0].find('\t') == std::string::npos) return false; auto t = me[0].find('\t'); auto who = "{\"name\":\"" + me[0].substr(t + 1) + "\",\"email\":\"" + me[0].substr(0, t) + "+" + me[0].substr(t + 1) + "@users.noreply.github.com\"}";
    std::string j = std::string("{\"message\":\"") + why + "\",\"branch\":\"main\",\"content\":\"" + Base64(body) + "\"" + (sha.empty() ? "" : ",\"sha\":\"" + sha + "\"") + ",\"committer\":" + who + ",\"author\":" + who + "}"; auto f = dir + L"cuerpo.json"; DWORD n;
    HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false; WriteFile(h, j.data(), (DWORD)j.size(), &n, nullptr); CloseHandle(h); return !Gh(L"api -X PUT repos/" + kR + L"/contents/" + path + L" --input \"" + f + L"\" --silent");
}
// Lee el índice de verdad (no la copia de la web), lo cambia y lo guarda. Si alguien lo tocó entretanto, se repite.
static bool Edit(const std::wstring& dir, const std::function<void(std::vector<std::string>&)>& change, const char* why) {
    for (int k = 0; k < 3 && !Halted(Halt); k++) {
        std::vector<std::string> sha, lines; bool have = !Gh(L"api repos/" + kR + L"/contents/indice.tsv --jq .sha", &sha) && !sha.empty(); if (have && Gh(L"api repos/" + kR + L"/contents/indice.tsv -H \"Accept: application/vnd.github.raw\"", &lines)) return false;
        change(lines); std::string all; for (auto& l : lines) if (!l.empty()) all += l + "\n"; if (Put(dir, L"indice.tsv", all, have ? sha[0] : "", why)) return true; Sleep(800);
    }
    return false;
}
// Quita un archivo del repositorio, si está.
static bool Erase(const std::wstring& path, const wchar_t* why) {
    std::vector<std::string> sha; if (Gh(L"api repos/" + kR + L"/contents/" + path + L" --jq .sha", &sha) || sha.empty() || sha[0].size() != 40) return std::any_of(sha.begin(), sha.end(), [](auto& l) { return l.find("Not Found") != l.npos; });      // no estaba; cualquier otro fallo es que no se sabe
    return !Gh(L"api -X DELETE repos/" + kR + L"/contents/" + path + L" -f message=\"" + why + L"\" -f branch=main -f sha=" + Wide(sha[0]) + L" --silent");
}
// Retirar es retirar del todo: la ficha, la miniatura, la copia de «creados» y los archivos. La ficha va lo primero: desde ahí nadie lo ve, aunque falle lo demás.
bool GalleryDrop(const std::wstring& id, std::wstring& error) {
    if (!GoodId(Utf8(id)) || !Local().empty()) return false; auto dir = NewTemp(); bool ok = Edit(dir, [&](std::vector<std::string>& l) { auto k = Utf8(id) + "\t"; l.erase(std::remove_if(l.begin(), l.end(), [&](auto& x) { return x.rfind(k, 0) == 0; }), l.end()); }, "Fondo retirado"); DropTemp(dir + L"x");
    if (!ok) { error = Tr(L"No se pudo retirar. Prueba otra vez.", L"It could not be removed. Try again."); return false; }
    bool clean = Erase(L"miniaturas/" + id + L".jpg", L"Miniatura retirada"); clean = Erase(L"creados/" + id + L".crea", L"Fondo retirado") && clean;
    std::vector<std::string> up; if (Gh(L"release view " + std::wstring(kTag) + L" -R " + kR + L" --json assets --jq \".assets[].name\"", &up)) clean = false;
    for (auto e : {L".mp4", L".jpg", L".crea", L".m4a"}) if (std::find(up.begin(), up.end(), Utf8(id + e)) != up.end() && Gh(L"release delete-asset " + std::wstring(kTag) + L" " + id + e + L" -R " + kR + L" --yes")) clean = false;
    if (!clean) error = Tr(L"Ya no sale en la galería, pero no se pudo borrar algún archivo. Retíralo otra vez.", L"It no longer shows in the gallery, but some file could not be deleted. Remove it again."); return clean;
}

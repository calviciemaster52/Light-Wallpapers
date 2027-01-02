// Cuentas y galería de la gente: habla con el servidor según servidor/CONTRATO.md. No usa internet directamente: eso es cosa de red.cpp.
// La contraseña se estira aquí (PBKDF2) y lo que viaja es el resultado; la sesión se guarda cifrada por Windows para este usuario, en su propio
// archivo, para que no acabe en una copia de los ajustes. Nada de esto se apunta en el registro.
#include "comunidad.h"
#include "json.h"
#include <bcrypt.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <algorithm>
#include <ctime>
#include <iterator>

static const int kRounds = 600000;

// ---------- Cuentas pequeñas ----------
static std::string Hex(const BYTE* p, size_t n) { std::string s; for (size_t k = 0; k < n; k++) { s += "0123456789abcdef"[p[k] >> 4]; s += "0123456789abcdef"[p[k] & 15]; } return s; }
static bool Bytes(const std::string& s, std::vector<BYTE>& out) { auto d = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }; if (s.empty() || s.size() % 2) return false; out.clear(); for (size_t k = 0; k < s.size(); k += 2) { int a = d(s[k]), b = d(s[k + 1]); if (a < 0 || b < 0) return false; out.push_back(BYTE(a << 4 | b)); } return true; }
static bool OnlyHex(const std::string& s, size_t n) { return s.size() == n && s.find_first_not_of("0123456789abcdef") == s.npos; }
static void Wipe(std::string& s) { if (!s.empty()) SecureZeroMemory(s.data(), s.size()); s.clear(); }
static std::string Plain(const std::wstring& pass) {      // siempre la misma escritura de las letras con tilde, se teclee como se teclee. Dinámica: no todos los SDK la traen en la misma librería
    using Fn = int(WINAPI*)(int, LPCWSTR, int, LPWSTR, int); static const Fn f = (Fn)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "NormalizeString"); std::wstring w(pass.size() * 4 + 16, 0); int n = f && !pass.empty() ? f(1, pass.c_str(), (int)pass.size(), w.data(), (int)w.size()) : 0;
    std::string s; if (n > 0) { w.resize(n); s = Utf8(w); SecureZeroMemory(w.data(), w.size() * 2); } else s = Utf8(pass); return s;
}
static std::string Salt() { BYTE b[16]; return BCryptGenRandom(nullptr, b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG) ? "" : Hex(b, sizeof b); }
static std::string Stretch(const std::wstring& pass, const std::string& salt, int rounds) {
    std::vector<BYTE> s; BYTE d[32]; if (!Bytes(salt, s)) return ""; auto p = Plain(pass); bool ok = !BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA256_ALG_HANDLE, (PUCHAR)p.data(), (ULONG)p.size(), s.data(), (ULONG)s.size(), rounds, d, sizeof d, 0); Wipe(p);
    auto r = ok ? Hex(d, sizeof d) : ""; SecureZeroMemory(d, sizeof d); return r;
}
static std::string Escape(const std::wstring& s) { std::string r; for (unsigned char c : Utf8(s)) if (isalnum(c) || c == '-' || c == '_' || c == '.') r += char(c); else { r += '%'; r += "0123456789ABCDEF"[c >> 4]; r += "0123456789ABCDEF"[c & 15]; } return r; }

// Un objeto JSON pequeño, campo a campo.
struct Body {
    std::string s = "{"; Body& Raw(const char* k, const std::string& v) { if (s.size() > 1) s += ','; s += Json::Quote(k) + ":" + v; return *this; } Body& Add(const char* k, const std::string& v) { return Raw(k, Json::Quote(v)); } Body& Add(const char* k, const std::wstring& v) { return Add(k, Utf8(v)); }
    Body& Code(const std::wstring& c) { std::wstring k; for (auto x : c) if (x != L' ') k += x; return k.empty() ? *this : Add("codigo", k); } std::string End() { return s + "}"; } ~Body() { Wipe(s); }
};

// ---------- La sesión ----------
static struct { SRWLOCK lock = SRWLOCK_INIT; bool read = false; std::string token; std::wstring user; long long ends = 0; } Se;
static std::wstring SessionFile() { return DataDir() + L"cuenta.dat"; }
static DATA_BLOB Seal() { static BYTE b[] = "Light Wallpapers: cuenta"; return {sizeof b, b}; }
static void ReadSession() {      // con el candado puesto
    if (Se.read) return; Se.read = true; HANDLE h = CreateFileW(SessionFile().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return; BYTE b[4096]; DWORD n = 0; BOOL ok = ReadFile(h, b, sizeof b, &n, nullptr); CloseHandle(h); if (!ok || !n) return;
    DATA_BLOB in{n, b}, out{}, seal = Seal(); if (!CryptUnprotectData(&in, nullptr, &seal, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return;      // de otro PC o de otro usuario: aquí no vale
    std::string s((char*)out.pbData, out.cbData); SecureZeroMemory(out.pbData, out.cbData); LocalFree(out.pbData); Json j; if (Json::Read(s, j) && j["token"].text.size() >= 32 && OnlyHex(j["token"].text, j["token"].text.size()) && j["caduca"].whole(0, 1ll << 50) > _time64(nullptr)) { Se.token = j["token"].text; Se.user = Tidy(Wide(j["usuario"].text), 20); Se.ends = j["caduca"].whole(0, 1ll << 50); } Wipe(s);
}
static void KeepSession(const std::string& token, long long ends, const std::wstring& user) {      // vacío: se cierra
    AcquireSRWLockExclusive(&Se.lock); Se.read = true; Wipe(Se.token); Se.token = token; Se.ends = ends; Se.user = user;
    if (token.empty()) DeleteFileW(SessionFile().c_str());
    else {
        auto s = Body().Add("token", token).Raw("caduca", std::to_string(ends)).Add("usuario", user).End(); DATA_BLOB in{(DWORD)s.size(), (BYTE*)s.data()}, out{}, seal = Seal();
        if (CryptProtectData(&in, nullptr, &seal, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) { auto to = SessionFile(), half = to + L".nuevo"; HANDLE h = CreateFileW(half.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n = 0; if (h != INVALID_HANDLE_VALUE) { bool ok = WriteFile(h, out.pbData, out.cbData, &n, nullptr) && n == out.cbData; CloseHandle(h); if (ok) MoveFileExW(half.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING); else DeleteFileW(half.c_str()); } LocalFree(out.pbData); }
        Wipe(s);
    }
    ReleaseSRWLockExclusive(&Se.lock);
}
std::string CloudToken() { AcquireSRWLockExclusive(&Se.lock); ReadSession(); auto t = Se.token; ReleaseSRWLockExclusive(&Se.lock); return t; }
std::wstring CloudUser() { AcquireSRWLockExclusive(&Se.lock); ReadSession(); auto t = Se.user; ReleaseSRWLockExclusive(&Se.lock); return t; }
bool CloudIn() { auto t = CloudToken(); bool in = !t.empty(); Wipe(t); return in; }

// ---------- Preguntar ----------
static Fault Failed(int status, const Json& j) {
    Fault f; if (status >= 200 && status < 300) return f; f.code = status ? j["error"].text : "red"; if (f.code.empty() || f.code.size() > 30 || f.code.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") != f.code.npos) f.code = status == 429 ? "demasiados" : status == 401 ? "sesion" : status == 404 ? "no_existe" : "servidor";
    f.field = j["campo"].text.substr(0, 30); f.wait = (int)j["espera"].whole(0, 90 * 86400); return f;
}
static Fault Ask(const wchar_t* verb, const std::wstring& path, const std::string& body, Json& out, bool auth, HANDLE cancel = nullptr, int seconds = 20, const wchar_t* type = L"application/json") {
    bool get = !wcscmp(verb, L"GET"); Call c{verb, path, auth ? CloudToken() : "", get ? nullptr : type, get ? nullptr : body.data(), get ? 0 : (DWORD)body.size(), seconds}; if (auth && c.token.empty()) return {"sesion"}; std::string t; int s = CloudSend(c, t, 2 << 20, cancel);
    if (!s && get && !cancel) { Sleep(600); s = CloudSend(c, t, 2 << 20, cancel); }      // leer otra vez no cambia nada; lo demás no se repite a ciegas
    bool ok = Json::Read(t, out); Wipe(t); auto mine = c.token; Wipe(c.token); if (s >= 200 && s < 300 && !ok) { Wipe(mine); return {"servidor"}; } auto f = Failed(s, out);
    if (auth && f.code == "sesion" && mine == CloudToken()) KeepSession("", 0, L"");      // caducada o cerrada desde otro sitio
    Wipe(mine); return f;
}
static Fault Ask(const wchar_t* verb, const std::wstring& path, const std::string& body, bool auth = true) { Json j; return Ask(verb, path, body, j, auth); }

std::wstring WaitSaid(long long s) {
    if (s < 90) return Tr(L"en un minuto", L"in a minute"); long long m = (s + 59) / 60; if (m < 90) return Tr(L"en ", L"in ") + std::to_wstring(m) + Tr(L" minutos", L" minutes"); long long h = (m + 59) / 60; return h < 48 ? Tr(L"en ", L"in ") + std::to_wstring(h) + Tr(L" horas", L" hours") : Tr(L"en ", L"in ") + std::to_wstring((h + 23) / 24) + Tr(L" días", L" days");
}
std::wstring FaultSaid(const Fault& f) {
    auto later = [&] { return f.wait ? Tr(L" Prueba ", L" Try ") + WaitSaid(f.wait) + L"." : std::wstring(Tr(L" Prueba más tarde.", L" Try later.")); };
    static const struct { const char* code; const wchar_t *es, *en; } all[] = {
        {"red", L"No se puede hablar con el servidor de cuentas. Comprueba tu conexión o prueba más tarde.", L"The account server can't be reached. Check your connection or try later."}, {"sesion", L"Tu sesión ha terminado. Entra otra vez.", L"Your session has ended. Sign in again."}, {"credenciales", L"El usuario, la contraseña o el código no son correctos.", L"The user, password or code is not correct."},
        {"falta_codigo", L"Escribe el código de tu aplicación de verificación.", L"Type the code from your authenticator app."}, {"codigo", L"Ese código no vale. Mira el que sale ahora en tu aplicación.", L"That code is not valid. Check the one your app shows now."}, {"bloqueada", L"Esta cuenta está bloqueada.", L"This account is blocked."}, {"permiso", L"Tu cuenta no puede hacer eso.", L"Your account can't do that."},
        {"no_existe", L"Eso ya no está.", L"That is no longer there."}, {"usuario_ocupado", L"Ese nombre de usuario ya está cogido. Prueba con otro.", L"That user name is taken. Try another."}, {"reto", L"La comprobación ha caducado. Prueba otra vez.", L"The check has expired. Try again."}, {"limite_fondos", L"Ya tienes 20 fondos subidos, que es el máximo. Retira alguno antes.", L"You already have 20 wallpapers uploaded, the limit. Remove one first."},
        {"filtrada", L"Esa contraseña aparece en listas de contraseñas robadas. Elige otra.", L"That password appears in lists of stolen passwords. Choose another."}, {"altas_cerradas", L"Ahora mismo no se pueden crear cuentas nuevas. Si ya tienes una, puedes entrar.", L"New accounts can't be created right now. If you already have one, you can sign in."}, {"limite_revision", L"Ya tienes dos fondos esperando revisión. Cuando se apruebe el primero podrás subir más.", L"You already have two wallpapers waiting for review. Once the first is approved you can upload more."},
        {"repetido", L"Ese fondo ya está en la galería.", L"That wallpaper is already in the gallery."}, {"grande", L"Pesa demasiado.", L"It is too large."}, {"huella", L"El archivo no ha llegado bien. Prueba otra vez.", L"The file did not arrive intact. Try again."}, {"contenido", L"El servidor no admite ese archivo.", L"The server does not accept that file."}, {"datos_ocultos", L"La imagen lleva datos ocultos y no se ha subido.", L"The picture has hidden data and was not uploaded."},
        {"sin_espacio", L"La galería está llena ahora mismo.", L"The gallery is full right now."}, {"contrasena", L"No se pudo preparar la contraseña en este PC.", L"The password could not be prepared on this PC."}, {"imagen", L"Esa imagen no se puede leer.", L"That picture can't be read."}, {"duda", L"Se cortó la conexión al final y no se sabe si llegó a subirse. Míralo en «Mis fondos» antes de repetir.", L"The connection dropped at the end and it is not known if it was uploaded. Check \"My wallpapers\" before trying again."}, {"preparar", L"No se pudo preparar la copia del fondo.", L"The copy of the wallpaper could not be prepared."}, {"cancelado", L"Cancelado.", L"Cancelled."}};
    if (!f) return L""; if (f.code == "demasiados") return Tr(L"Demasiados intentos.", L"Too many tries.") + later(); if (f.code == "limite_subida") return Tr(L"Solo se puede subir un fondo por hora.", L"Only one wallpaper can be uploaded per hour.") + later(); if (f.code == "saturado") return Tr(L"Hay mucha gente ahora mismo.", L"It is very busy right now.") + later();
    if (f.code == "datos") return f.field == "usuario" ? Tr(L"El usuario lleva de 3 a 20 letras minúsculas sin tilde, números o «_», y empieza por letra.", L"The user name takes 3 to 20 lowercase letters, numbers or \"_\", and starts with a letter.") : f.field == "nombre" ? Tr(L"Ese nombre no vale: de 1 a 40 letras y sin direcciones web.", L"That name is not valid: 1 to 40 letters and no web addresses.") : f.field == "titulo" ? Tr(L"Ese título no vale: no puede llevar direcciones web.", L"That title is not valid: it can't have web addresses.") : f.field == "texto" ? Tr(L"Ese texto no vale: no puede llevar direcciones web.", L"That text is not valid: it can't have web addresses.") : Tr(L"Hay algún dato que no vale.", L"Some detail is not valid.");
    for (auto& a : all) if (f.code == a.code) return Tr(a.es, a.en); return Tr(L"El servidor ha tenido un problema. Prueba más tarde.", L"The server had a problem. Try later.");
}

// ---------- Entrar y crear la cuenta ----------
bool PassLeaked(const std::wstring& pass) {      // si no se puede preguntar, no se estorba
    auto p = Plain(pass); BYTE d[20]; bool ok = !BCryptHash(BCRYPT_SHA1_ALG_HANDLE, nullptr, 0, (PUCHAR)p.data(), (ULONG)p.size(), d, sizeof d); Wipe(p); if (!ok) return false; auto h = Hex(d, sizeof d); std::string t; if (CloudSend({L"GET", L"/v1/filtradas/" + Wide(h.substr(0, 5)), "", nullptr, nullptr, 0, 8}, t, 1 << 20, nullptr) != 200) return false;
    for (auto& c : t) c = (char)tolower((unsigned char)c); auto at = t.find(h.substr(5) + ":"); return at != t.npos && atoi(t.c_str() + at + 36) > 0;
}
static struct { SRWLOCK lock = SRWLOCK_INIT; std::string task, proof; ULONGLONG at = 0; } Rb;      // la cuenta contra los robots, ya hecha y sin gastar
static Fault Robot() {      // con el candado puesto
    if (!Rb.proof.empty() && GetTickCount64() - Rb.at < 8 * 60000) return {}; Rb.proof.clear(); Json j; if (auto f = Ask(L"POST", L"/v1/reto", "{}", j, false)) return f; auto task = j["reto"].text; int bits = (int)j["bits"].whole(0, 99); if (task.empty() || task.size() > 300 || bits > 26) return {"servidor"};
    Rb.at = GetTickCount64(); for (unsigned long long k = 0;; k++) { auto s = task + ":" + std::to_string(k); BYTE d[32]; if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)s.data(), (ULONG)s.size(), d, sizeof d)) return {"servidor"}; UINT top = UINT(d[0]) << 24 | d[1] << 16 | d[2] << 8 | d[3]; if (!bits || !(top >> (32 - bits))) { Rb.task = task; Rb.proof = std::to_string(k); return {}; } if (GetTickCount64() - Rb.at > 9 * 60000) return {"reto"}; }
}
void CloudWarm() { AcquireSRWLockExclusive(&Rb.lock); Robot(); ReleaseSRWLockExclusive(&Rb.lock); }
static Fault Opened(const Json& j, const std::wstring& user) { auto& t = j["token"].text; if (t.size() < 32 || t.size() > 256 || !OnlyHex(t, t.size())) return {"servidor"}; KeepSession(t, j["caduca"].whole(0, 1ll << 50), user); return {}; }
Fault CloudJoin(const std::wstring& user, const std::wstring& name, const std::wstring& pass, std::wstring& recovery, HANDLE cancel) {
    auto salt = Salt(), key = Stretch(pass, salt, kRounds); if (key.empty()) return {"contrasena"}; AcquireSRWLockExclusive(&Rb.lock); auto f = Robot(); auto task = Rb.task, proof = std::exchange(Rb.proof, ""); ReleaseSRWLockExclusive(&Rb.lock); if (f) return f; Json j;
    f = Ask(L"POST", L"/v1/cuenta", Body().Add("usuario", user).Add("nombre", name).Add("sal", salt).Add("clave", key).Add("reto", task).Add("prueba", proof).End(), j, false, cancel, 30); Wipe(key); if (f) return f; recovery = Tidy(Wide(j["recuperacion"].text), 60); return Opened(j, user);
}
static Fault KeyOf(const std::wstring& user, const std::wstring& pass, std::string& key) {
    Json j; if (auto f = Ask(L"POST", L"/v1/sal", Body().Add("usuario", user).End(), j, false)) return f; int rounds = (int)j["vueltas"].whole(0, 1 << 30); if (!OnlyHex(j["sal"].text, 32) || rounds < kRounds || rounds > 5000000) return {"servidor"};      // menos vueltas de las nuestras sería alguien intentando abaratar la contraseña
    key = Stretch(pass, j["sal"].text, rounds); return key.empty() ? Fault{"contrasena"} : Fault{};
}
static Fault MyKey(const std::wstring& pass, std::string& key) { auto u = CloudUser(); return u.empty() ? Fault{"sesion"} : KeyOf(u, pass, key); }
Fault CloudEnter(const std::wstring& user, const std::wstring& pass, const std::wstring& code) {
    std::string key; if (auto f = KeyOf(user, pass, key)) return f; Json j; auto f = Ask(L"POST", L"/v1/entrar", Body().Add("usuario", user).Add("clave", key).Code(code).End(), j, false); Wipe(key); return f ? f : Opened(j, user);
}
Fault CloudRecover(const std::wstring& user, const std::wstring& recovery, const std::wstring& pass, const std::wstring& code, std::wstring& fresh) {
    auto salt = Salt(), key = Stretch(pass, salt, kRounds); if (key.empty()) return {"contrasena"}; Json j; auto f = Ask(L"POST", L"/v1/recuperar", Body().Add("usuario", user).Add("recuperacion", recovery).Add("sal", salt).Add("clave", key).Code(code).End(), j, false); Wipe(key); if (f) return f; fresh = Tidy(Wide(j["recuperacion"].text), 60); return Opened(j, user);
}
Fault CloudLeave(bool everywhere) { auto f = Ask(L"POST", L"/v1/sesion/cerrar", everywhere ? "{\"todas\":true}" : "{}"); if (f && everywhere && f.code != "sesion") return f; KeepSession("", 0, L""); return {}; }      // salir de este PC funciona aunque no haya internet
static Fault ReadMe(Me& me) {
    Json j; if (auto f = Ask(L"GET", L"/v1/yo", "", j, true)) return f; me = {}; me.user = Tidy(Wide(j["usuario"].text), 20); me.name = Tidy(Wide(j["nombre"].text), 40); me.photo = Wide(j["foto"].text); if (!GoodName(me.photo)) me.photo.clear();
    me.two = j["dos_pasos"].flag; me.admin = j["admin"].flag; me.spare = (int)j["codigos_restantes"].whole(0, 99); me.next = j["proxima_subida"].whole(0, 1ll << 50); return me.user.empty() ? Fault{"servidor"} : Fault{};
}
Fault CloudStart(Me& me) {
    AcquireSRWLockExclusive(&Se.lock); ReadSession(); bool old = !Se.token.empty() && Se.ends - _time64(nullptr) < 20 * 86400; auto user = Se.user; ReleaseSRWLockExclusive(&Se.lock);
    if (old) { Json j; if (!Ask(L"POST", L"/v1/sesion/renovar", "{}", j, true)) Opened(j, user); } return ReadMe(me);
}

// ---------- La cuenta ----------
Fault CloudPass(const std::wstring& now, const std::wstring& pass, const std::wstring& code) {
    std::string was; if (auto f = MyKey(now, was)) return f; auto salt = Salt(), key = Stretch(pass, salt, kRounds); if (key.empty()) return {"contrasena"}; auto f = Ask(L"POST", L"/v1/clave", Body().Add("actual", was).Add("sal", salt).Add("clave", key).Code(code).End()); Wipe(was); Wipe(key); return f;
}
static Fault WithKey(const wchar_t* path, const std::wstring& pass, const std::wstring& code, Json& j) { std::string key; if (auto f = MyKey(pass, key)) return f; auto f = Ask(L"POST", path, Body().Add("clave", key).Code(code).End(), j, true); Wipe(key); return f; }
static std::vector<std::wstring> Codes(const Json& j) { std::vector<std::wstring> v; for (auto& c : j["codigos"].list) if (!c.text.empty() && v.size() < 20) v.push_back(Tidy(Wide(c.text), 30)); return v; }
Fault CloudFreshCode(const std::wstring& pass, const std::wstring& code, std::wstring& recovery) { Json j; auto f = WithKey(L"/v1/recuperacion", pass, code, j); if (!f) recovery = Tidy(Wide(j["recuperacion"].text), 60); return f; }
Fault CloudTwoStart(const std::wstring& pass, std::wstring& secret, std::wstring& link) { Json j; auto f = WithKey(L"/v1/dos-pasos/empezar", pass, L"", j); if (f) return f; secret = Wide(j["secreto"].text); link = Wide(j["otpauth"].text); return secret.empty() || secret.size() > 128 || secret.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ234567") != secret.npos || link.rfind(L"otpauth://totp/", 0) || link.size() > 400 ? Fault{"servidor"} : Fault{}; }
Fault CloudTwoOn(const std::wstring& code, std::vector<std::wstring>& spare) { Json j; auto f = Ask(L"POST", L"/v1/dos-pasos/activar", Body().Code(code).End(), j, true); if (!f) spare = Codes(j); return f; }
Fault CloudTwoOff(const std::wstring& pass, const std::wstring& code) { Json j; return WithKey(L"/v1/dos-pasos/quitar", pass, code, j); }
Fault CloudTwoSpare(const std::wstring& pass, const std::wstring& code, std::vector<std::wstring>& spare) { Json j; auto f = WithKey(L"/v1/dos-pasos/codigos", pass, code, j); if (!f) spare = Codes(j); return f; }
Fault CloudErase(const std::wstring& pass, const std::wstring& code) { Json j; auto f = WithKey(L"/v1/yo/borrar", pass, code, j); if (!f) KeepSession("", 0, L""); return f; }
Fault CloudName(const std::wstring& name) { return Ask(L"PATCH", L"/v1/yo", Body().Add("nombre", name).End()); }
Fault CloudExport(const std::wstring& file) { auto t = CloudToken(); if (t.empty()) return {"sesion"}; bool ok = CloudFetch(L"/v1/yo/datos", file, 0, "", t, 20 << 20); Wipe(t); return ok ? Fault{} : Fault{"red"}; }

// La foto se recorta cuadrada y se guarda nueva: ni ubicación, ni modelo de cámara, ni nada más que los colores.
static bool Face(const std::wstring& from, std::string& out) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); Com<IWICImagingFactory> f; Com<IWICBitmapDecoder> d; Com<IWICBitmapFrameDecode> b; UINT w = 0, h = 0; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put()))) || FAILED(f->CreateDecoderFromFilename(from.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put())) || FAILED(d->GetFrame(0, b.put())) || FAILED(b->GetSize(&w, &h)) || w < 8 || h < 8 || double(w) * h > 4e8) return false;
    int turn = 1; Com<IWICMetadataQueryReader> q; if (SUCCEEDED(b->GetMetadataQueryReader(q.put()))) { PROPVARIANT v; PropVariantInit(&v); if (SUCCEEDED(q->GetMetadataByName(L"/app1/ifd/{ushort=274}", &v)) && v.vt == VT_UI2 && v.uiVal >= 1 && v.uiVal <= 8) turn = v.uiVal; PropVariantClear(&v); }
    static const int turns[] = {0, 0, WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate180, WICBitmapTransformFlipVertical, WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate90, WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate270};
    double z = std::min(1., 400. / std::min(w, h)); UINT sw = std::max(1u, UINT(w * z + .5)), sh = std::max(1u, UINT(h * z + .5)), side = std::min(sw, sh); WICRect mid{INT(sw - side) / 2, INT(sh - side) / 2, INT(side), INT(side)};
    Com<IWICBitmapScaler> s; Com<IWICFormatConverter> c; Com<IWICBitmapClipper> k; Com<IWICBitmap> all; Com<IWICBitmapFlipRotator> r; if (FAILED(f->CreateBitmapScaler(s.put())) || FAILED(s->Initialize(b, sw, sh, WICBitmapInterpolationModeFant)) || FAILED(f->CreateFormatConverter(c.put())) || FAILED(c->Initialize(s, GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(f->CreateBitmapClipper(k.put())) || FAILED(k->Initialize(c, &mid)) || FAILED(f->CreateBitmapFromSource(k, WICBitmapCacheOnLoad, all.put())) || FAILED(f->CreateBitmapFlipRotator(r.put())) || FAILED(r->Initialize(all, WICBitmapTransformOptions(turns[turn])))) return false;
    for (float good : {.88f, .75f, .6f, .4f}) {
        Com<IStream> m; Com<IWICBitmapEncoder> e; Com<IWICBitmapFrameEncode> g; Com<IPropertyBag2> bag; WICPixelFormatGUID px = GUID_WICPixelFormat24bppBGR; if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, m.put())) || FAILED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, e.put())) || FAILED(e->Initialize(m, WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(g.put(), bag.put()))) return false;
        PROPBAG2 o{}; wchar_t name[] = L"ImageQuality"; o.pstrName = name; VARIANT v; VariantInit(&v); v.vt = VT_R4; v.fltVal = good; bag->Write(1, &o, &v); if (FAILED(g->Initialize(bag)) || FAILED(g->SetSize(side, side)) || FAILED(g->SetPixelFormat(&px)) || FAILED(g->WriteSource(r, nullptr)) || FAILED(g->Commit()) || FAILED(e->Commit())) return false;
        STATSTG t{}; if (FAILED(m->Stat(&t, STATFLAG_NONAME)) || t.cbSize.QuadPart < 100) return false; if (t.cbSize.QuadPart > 100000) continue; out.resize(size_t(t.cbSize.QuadPart)); LARGE_INTEGER zero{}; ULONG n = 0; return SUCCEEDED(m->Seek(zero, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(m->Read(out.data(), (ULONG)out.size(), &n)) && n == out.size();
    }
    return false;
}
Fault CloudFace(const std::wstring& file) { if (file.empty()) return Ask(L"DELETE", L"/v1/yo/foto", ""); std::string b; if (!Face(file, b)) return {"imagen"}; Json j; return Ask(L"PUT", L"/v1/yo/foto", b, j, true, nullptr, 60, L"image/jpeg"); }
std::wstring CloudFaceFile(const std::wstring& photo) {
    if (!GoodName(photo)) return L""; auto d = DataDir() + L"galeria\\"; CreateDirectoryW(d.c_str(), nullptr); auto to = d + L"foto-" + photo + L".jpg"; if (Exists(to)) return to;      // una foto nueva lleva otro nombre: la guardada siempre vale
    auto half = to + L"." + std::to_wstring(GetCurrentThreadId()); return CloudFetch(L"/v1/fotos/" + photo, half, 0, "", "", 120000) && KindLooks(half, L"imagen") && MoveFileExW(half.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING) ? to : (DeleteFileW(half.c_str()), L"");
}

// ---------- Los fondos ----------
static bool Card(const Json& j, Shared& s) {      // una ficha que no encaje exactamente se descarta sin más
    s = {}; s.id = Wide(j["id"].text); s.kind = Wide(j["tipo"].text); if (!GoodName(s.id) || (s.kind != L"video" && s.kind != L"imagen" && s.kind != L"creado")) return false; s.title = Tidy(Wide(j["titulo"].text), 60); s.author = Tidy(Wide(j["autor"].text), 40); s.user = Tidy(Wide(j["usuario"].text), 20); if (s.author.empty()) s.author = s.user; for (auto& c : j["categorias"].list) s.tag += (s.tag.empty() ? L"" : L",") + Wide(c.text); s.tag = Tidy(s.tag, 64);
    s.license = Tidy(Wide(j["licencia"].text), 20); s.w = (UINT)j["ancho"].whole(0, 16384); s.h = (UINT)j["alto"].whole(0, 16384); s.seconds = (UINT)j["segundos"].whole(0, 86400); s.bytes = (ULONGLONG)j["bytes"].whole(0, 300ll << 20); s.sha = j["sha256"].text; s.thumbBytes = (ULONGLONG)j["mini_bytes"].whole(0, 400000); s.thumbSha = j["mini_sha256"].text; s.date = Tidy(Wide(j["fecha"].text), 10);
    s.soundBytes = (ULONGLONG)j["sonido_bytes"].whole(0, 60000000); s.soundSha = j["sonido_sha256"].text; s.votes = (int)j["votos"].whole(0, 1 << 30); s.reviews = (int)j["resenas"].whole(0, 1 << 30); s.stars = float(std::clamp(j["nota"].number, 0., 5.)); s.house = j["casa"].flag; s.net = !s.house; s.voted = j["mi_voto"].flag || j["mi_voto"].number > 0; s.myStars = (int)j["mi_resena"]["estrellas"].whole(0, 5); s.myText = Tidy(Wide(j["mi_resena"]["texto"].text), 500); s.photo = Wide(j["foto"].text); if (!GoodName(s.photo)) s.photo.clear(); s.state = Tidy(Wide(j["estado"].text), 12); s.reason = Tidy(Wide(j["motivo"].text), 200);
    return !s.title.empty() && s.bytes && s.thumbBytes && OnlyHex(s.sha, 64) && OnlyHex(s.thumbSha, 64) && (!s.soundBytes || OnlyHex(s.soundSha, 64));
}
static void Cards(const Json& list, std::vector<Shared>& out) { for (auto& j : list.list) if (Shared s; Card(j, s)) out.push_back(std::move(s)); }
static Review Said(const Json& j) { Review r; r.id = Wide(j["id"].text); if (j["id"].kind == Json::NUMBER) r.id = std::to_wstring(j["id"].whole(0, 1ll << 50)); r.user = Tidy(Wide(j["usuario"].text), 20); r.author = Tidy(Wide(j["autor"].text), 40); if (r.author.empty()) r.author = r.user; r.photo = Wide(j["foto"].text); if (!GoodName(r.photo)) r.photo.clear(); r.text = Tidy(Wide(j["texto"].text), 500); r.date = Tidy(Wide(j["fecha"].text), 10); r.stars = (int)j["estrellas"].whole(0, 5); return r; }
static bool GoodReview(const std::wstring& id) { return !id.empty() && id.size() < 64 && std::all_of(id.begin(), id.end(), [](wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-'; }); }
static std::wstring At(const std::wstring& id, const wchar_t* tail = L"") { return L"/v1/fondos/" + id + tail; }
Fault CloudList(const Seek& q, int page, std::vector<Shared>& out, bool& more) {
    static const wchar_t* const sorts[] = {L"recientes", L"votos", L"nota"}; std::wstring p = L"/v1/fondos?orden=" + std::wstring(sorts[std::clamp(q.sort, 0, 2)]) + L"&pagina=" + std::to_wstring(page); auto add = [&](const wchar_t* k, const std::wstring& v) { if (!v.empty()) p += std::wstring(L"&") + k + L"=" + Wide(Escape(v)); }; add(L"texto", q.text.substr(0, 60)); add(L"categoria", q.tag); add(L"tipo", q.kind); add(L"autor", q.author);
    Json j; if (auto f = Ask(L"GET", p, "", j, CloudIn())) { if (f.code != "sesion") return f; if (auto g = Ask(L"GET", p, "", j, false)) return g; } Cards(j["fondos"], out); more = j["mas"].flag; return {};      // con la sesión caducada se ve igual, solo que sin saber qué se ha votado
}
Fault CloudMine(std::vector<Shared>& out) { Json j; auto f = Ask(L"GET", L"/v1/yo/fondos", "", j, true); if (!f) Cards(j["fondos"], out); return f; }
Fault CloudVote(const std::wstring& id, bool up, int& votes) { if (!GoodName(id)) return {"datos"}; Json j; auto f = Ask(up ? L"PUT" : L"DELETE", At(id, L"/voto"), "", j, true); if (!f) votes = (int)j["votos"].whole(0, 1 << 30); return f; }
Fault CloudReviews(const std::wstring& id, int page, std::vector<Review>& out, bool& more) { if (!GoodName(id)) return {"datos"}; Json j; auto f = Ask(L"GET", At(id, L"/resenas?pagina=") + std::to_wstring(page), "", j, false); if (f) return f; for (auto& r : j["resenas"].list) if (out.size() < 500) if (auto s = Said(r); s.stars && GoodReview(s.id)) out.push_back(s); more = j["mas"].flag; return f; }
Fault CloudReview(const std::wstring& id, int stars, const std::wstring& text) { if (!GoodName(id)) return {"datos"}; return stars ? Ask(L"PUT", At(id, L"/resena"), Body().Raw("estrellas", std::to_string(std::clamp(stars, 1, 5))).Add("texto", Tidy(text, 500)).End()) : Ask(L"DELETE", At(id, L"/resena"), ""); }
Fault CloudReport(const std::wstring& id, bool review, int why, const std::wstring& text) { static const char* const all[] = {"derechos", "inapropiado", "enganoso", "otro"}; if (review ? !GoodReview(id) : !GoodName(id)) return {"datos"}; return Ask(L"POST", (review ? L"/v1/resenas/" : L"/v1/fondos/") + id + L"/denuncia", Body().Add("motivo", std::string(all[std::clamp(why, 0, 3)])).Add("texto", Tidy(text, 500)).End()); }
Fault CloudDrop(const std::wstring& id) { return GoodName(id) ? Ask(L"DELETE", At(id), "") : Fault{"datos"}; }

static std::string TagList(const std::wstring& tags) { std::string r = "["; for (size_t i = 0; i < tags.size();) { auto e = std::min(tags.find(L',', i), tags.size()); if (e > i) r += (r.size() > 1 ? "," : "") + Json::Quote(Utf8(tags.substr(i, e - i))); i = e + 1; } return r + "]"; }
Fault CloudEdit(const std::wstring& id, const std::wstring& title, const std::wstring& tags) { return GoodName(id) ? Ask(L"PATCH", At(id), Body().Add("titulo", Tidy(title, 60)).Raw("categorias", TagList(tags)).End()) : Fault{"datos"}; }

// ---------- Subir ----------
Fault CloudUpload(const Upload& u, std::wstring& state, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error) {
    auto halted = [&] { return cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0; }; Me me; if (auto f = ReadMe(me)) return f; if (auto left = me.next - _time64(nullptr); left > 0) return {"limite_subida", "", (int)std::min(left, 7200ll)};      // antes de preparar nada
    Shared s; auto base = CloudReady(u, s, fn, ctx, cancel, error); if (base.empty()) return {"preparar"}; struct Tidy_ { std::wstring f; ~Tidy_() { DropTemp(f); } } tidy{base}; if (fn) fn(STEP_UPLOAD, ctx);
    auto file = [](ULONGLONG n, const std::string& sha) { return Body().Raw("bytes", std::to_string(n)).Add("sha256", sha).End(); };
    Body b; b.Add("tipo", s.kind).Add("titulo", s.title).Raw("categorias", TagList(s.tag)).Add("licencia", s.license).Raw("es_mio", "true").Raw("ancho", std::to_string(s.w)).Raw("alto", std::to_string(s.h)).Raw("segundos", std::to_string(s.seconds)).Raw("archivo", file(s.bytes, s.sha)).Raw("miniatura", file(s.thumbBytes, s.thumbSha)); if (s.soundBytes) b.Raw("sonido", file(s.soundBytes, s.soundSha));
    Json j; if (auto f = Ask(L"POST", L"/v1/subidas", b.End(), j, true, cancel, 30)) return halted() ? Fault{"cancelado"} : f; auto id = Wide(j["subida"].text); auto piece = (DWORD)j["trozo"].whole(0, 4 << 20); if (!GoodReview(id) || piece < 65536) return {"servidor"}; auto path = L"/v1/subidas/" + id;
    auto stop = [&](Fault f) { bool h = halted(); Ask(L"DELETE", path, ""); return h ? Fault{"cancelado"} : f; };      // nada a medias arriba
    ULONGLONG sent = 0, total = s.bytes + s.thumbBytes + s.soundBytes; const struct { const wchar_t* name; std::wstring file; ULONGLONG size; } parts[] = {{L"miniatura", base + L".mini.jpg", s.thumbBytes}, {L"archivo", base + KindTail(s.kind), s.bytes}, {L"sonido", base + L".m4a", s.soundBytes}};
    for (auto& p : parts) {
        if (!p.size) continue; HANDLE h = CreateFileW(p.file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr); if (h == INVALID_HANDLE_VALUE) return stop({"huella"}); std::string buf; Fault f;
        for (ULONGLONG at = 0; at < p.size && !f; at += buf.size()) {
            buf.resize(size_t(std::min<ULONGLONG>(piece, p.size - at))); DWORD n = 0; if (!ReadFile(h, buf.data(), (DWORD)buf.size(), &n, nullptr) || n != buf.size()) { f = {"huella"}; break; }
            for (int k = 0; k < 5; k++) { Json r; f = Ask(L"PUT", path + L"/" + p.name + L"/" + std::to_wstring(at / piece), buf, r, true, cancel, 120, L"application/octet-stream"); if (!f || halted() || (f.code != "red" && f.code != "servidor" && f.code != "saturado" && f.code != "demasiados")) break; DWORD rest = std::max(f.wait, 1 << k) * 1000; if (!cancel) Sleep(rest); else if (WaitForSingleObject(cancel, rest) == WAIT_OBJECT_0) break; }      // repetir un trozo es inofensivo
            sent += buf.size(); if (fn && !f) fn(int(sent * 99 / total), ctx);
        }
        CloseHandle(h); if (f || halted()) return stop(f);
    }
    Json r; auto f = Ask(L"POST", path + L"/terminar", "{}", r, true, nullptr, 90); if (f.code == "red") { Sleep(1500); f = Ask(L"POST", path + L"/terminar", "{}", r, true, nullptr, 90); if (f.code == "no_existe") return {"duda"}; }      // si se perdió la respuesta, puede que ya esté hecho
    if (f) return f.code == "red" ? Fault{"duda"} : stop(f); state = Tidy(Wide(r["estado"].text), 12); return {};
}

// ---------- Para quien lleva la galería ----------
Fault CloudQueue(Queue& q) {
    Json j; if (auto f = Ask(L"GET", L"/v1/admin/cola", "", j, true)) return f; static const struct { const char* code; const wchar_t *es, *en; } whys[] = {{"derechos", L"no es suyo", L"not theirs"}, {"inapropiado", L"inapropiado", L"inappropriate"}, {"enganoso", L"engañoso", L"misleading"}, {"otro", L"otro motivo", L"other"}};
    for (auto& c : j["fondos"].list) { Shared s; if (!Card(c, s)) continue; if (s.state.empty()) s.state = L"revision"; s.reason.clear(); for (auto& d : c["denuncias"].list) { for (auto& w : whys) if (d["motivo"].text == w.code) s.reason += (s.reason.empty() ? L"" : L" · ") + std::wstring(Tr(w.es, w.en)); if (auto t = Tidy(Wide(d["texto"].text), 120); !t.empty()) s.reason += L": " + t; } q.items.push_back(s); }
    for (auto& c : j["resenas"].list) if (auto r = Said(c); GoodReview(r.id)) q.reviews.push_back(r); return {};
}
Fault CloudJudge(const std::wstring& id, bool review, bool good, const std::wstring& why) { if (review ? !GoodReview(id) : !GoodName(id)) return {"datos"}; Body b; b.Add("accion", std::string(good ? "publicar" : review ? "borrar" : "rechazar")); if (!why.empty()) b.Add("motivo", Tidy(why, 200)); return Ask(L"POST", (review ? L"/v1/admin/resenas/" : L"/v1/admin/fondos/") + id, b.End()); }
Fault CloudBan(const std::wstring& user, bool on) { if (user.empty() || user.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789_") != user.npos) return {"datos"}; return Ask(L"POST", L"/v1/admin/usuarios/" + user, Body().Add("accion", std::string(on ? "bloquear" : "desbloquear")).End()); }

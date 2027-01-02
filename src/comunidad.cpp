// Cuentas y galería de la gente: habla con el servidor según servidor/CONTRATO.md. No usa internet directamente: eso es cosa de red.cpp.
// La contraseña se estira aquí (PBKDF2) y lo que viaja es el resultado; la sesión se guarda cifrada por Windows para este usuario, en su propio
// archivo, para que no acabe en una copia de los ajustes. Nada de esto se apunta en el registro.
#include "web.h"
#include "nube.h"
#include <bcrypt.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <algorithm>
#include <ctime>
#include <iterator>

using namespace Web;

// ---------- Cuentas pequeñas ----------
namespace Web {
std::string Hex(const BYTE* p, size_t n) { std::string s; for (size_t k = 0; k < n; k++) { s += "0123456789abcdef"[p[k] >> 4]; s += "0123456789abcdef"[p[k] & 15]; } return s; }
bool Bytes(const std::string& s, std::vector<BYTE>& out) { auto d = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }; if (s.empty() || s.size() % 2) return false; out.clear(); for (size_t k = 0; k < s.size(); k += 2) { int a = d(s[k]), b = d(s[k + 1]); if (a < 0 || b < 0) return false; out.push_back(BYTE(a << 4 | b)); } return true; }
bool OnlyHex(const std::string& s, size_t n) { return s.size() == n && s.find_first_not_of("0123456789abcdef") == s.npos; }
void Wipe(std::string& s) { if (!s.empty()) SecureZeroMemory(s.data(), s.size()); s.clear(); }
static std::string Plain(const std::wstring& pass) {      // siempre la misma escritura de las letras con tilde, se teclee como se teclee. Dinámica: no todos los SDK la traen en la misma librería
    using Fn = int(WINAPI*)(int, LPCWSTR, int, LPWSTR, int); static const Fn f = (Fn)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "NormalizeString"); std::wstring w(pass.size() * 4 + 16, 0); int n = f && !pass.empty() ? f(1, pass.c_str(), (int)pass.size(), w.data(), (int)w.size()) : 0;
    std::string s; if (n > 0) { w.resize(n); s = Utf8(w); SecureZeroMemory(w.data(), w.size() * 2); } else s = Utf8(pass); return s;
}
std::string Salt() { BYTE b[16]; return BCryptGenRandom(nullptr, b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG) ? "" : Hex(b, sizeof b); }
std::string Stretch(const std::wstring& pass, const std::string& salt, int rounds) {
    std::vector<BYTE> s; BYTE d[32]; if (!Bytes(salt, s)) return ""; auto p = Plain(pass); bool ok = !BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA256_ALG_HANDLE, (PUCHAR)p.data(), (ULONG)p.size(), s.data(), (ULONG)s.size(), rounds, d, sizeof d, 0); Wipe(p);
    auto r = ok ? Hex(d, sizeof d) : ""; SecureZeroMemory(d, sizeof d); return r;
}
}
static std::string Escape(const std::wstring& s) { std::string r; for (unsigned char c : Utf8(s)) if (isalnum(c) || c == '-' || c == '_' || c == '.') r += char(c); else { r += '%'; r += "0123456789ABCDEF"[c >> 4]; r += "0123456789ABCDEF"[c & 15]; } return r; }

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
    AcquireSRWLockExclusive(&Se.lock); ReadSession(); auto was = Se.user; Wipe(Se.token); Se.token = token; Se.ends = ends; Se.user = user;
    if (token.empty()) DeleteFileW(SessionFile().c_str());
    else {
        auto s = Body().Add("token", token).Raw("caduca", std::to_string(ends)).Add("usuario", user).End(); DATA_BLOB in{(DWORD)s.size(), (BYTE*)s.data()}, out{}, seal = Seal();
        if (CryptProtectData(&in, nullptr, &seal, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) { auto to = SessionFile(), half = to + L".nuevo"; HANDLE h = CreateFileW(half.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n = 0; if (h != INVALID_HANDLE_VALUE) { bool ok = WriteFile(h, out.pbData, out.cbData, &n, nullptr) && n == out.cbData; CloseHandle(h); if (ok) MoveFileExW(half.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING); else DeleteFileW(half.c_str()); } LocalFree(out.pbData); }
        Wipe(s);
    }
    ReleaseSRWLockExclusive(&Se.lock); if (!was.empty() && was != user) VaultForget(was, false);      // sin sesión, la llave de la nube no se queda en el PC
}
std::string CloudToken() { AcquireSRWLockExclusive(&Se.lock); ReadSession(); auto t = Se.token; ReleaseSRWLockExclusive(&Se.lock); return t; }
std::wstring CloudUser() { AcquireSRWLockExclusive(&Se.lock); ReadSession(); auto t = Se.user; ReleaseSRWLockExclusive(&Se.lock); return t; }
bool CloudIn() { auto t = CloudToken(); bool in = !t.empty(); Wipe(t); return in; }

// ---------- Preguntar ----------
namespace Web {
Fault Failed(int status, const Json& j) {
    Fault f; if (status >= 200 && status < 300) return f; f.code = status ? j["error"].text : "red"; if (f.code.empty() || f.code.size() > 30 || f.code.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") != f.code.npos) f.code = status == 429 ? "demasiados" : status == 401 ? "sesion" : status == 404 ? "no_existe" : "servidor";
    f.field = j["campo"].text.substr(0, 30); f.wait = (int)j["espera"].whole(0, 90 * 86400); return f;
}
Fault Ask(const wchar_t* verb, const std::wstring& path, const std::string& body, Json& out, bool auth, HANDLE cancel, int seconds, const wchar_t* type) {
    bool get = !wcscmp(verb, L"GET"); Call c{verb, path, auth ? CloudToken() : "", get ? nullptr : type, get ? nullptr : body.data(), get ? 0 : (DWORD)body.size(), seconds}; if (auth && c.token.empty()) return {"sesion"}; std::string t; int s = CloudSend(c, t, 2 << 20, cancel);
    if (!s && get && !cancel) { Sleep(600); s = CloudSend(c, t, 2 << 20, cancel); }      // leer otra vez no cambia nada; lo demás no se repite a ciegas
    bool ok = Json::Read(t, out); Wipe(t); auto mine = c.token; Wipe(c.token); if (s >= 200 && s < 300 && !ok) { Wipe(mine); return {"servidor"}; } auto f = Failed(s, out);
    if (auth && f.code == "sesion" && mine == CloudToken()) KeepSession("", 0, L"");      // caducada o cerrada desde otro sitio
    Wipe(mine); return f;
}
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
        {"no_existe", L"Eso ya no está.", L"That is no longer there."}, {"usuario_ocupado", L"Ese nombre de usuario ya está cogido. Prueba con otro.", L"That user name is taken. Try another."}, {"reto", L"La comprobación ha caducado. Prueba otra vez.", L"The check has expired. Try again."}, {"limite_fondos", L"Has llegado al máximo de fondos de tu cuenta: 5 la primera semana y 20 después. Retira alguno antes.", L"Your account has reached its limit: 5 wallpapers in the first week and 20 after that. Remove one first."},
        {"filtrada", L"Esa contraseña aparece en listas de contraseñas robadas. Elige otra.", L"That password appears in lists of stolen passwords. Choose another."}, {"altas_cerradas", L"Ahora mismo no se pueden crear cuentas nuevas. Si ya tienes una, puedes entrar.", L"New accounts can't be created right now. If you already have one, you can sign in."}, {"limite_revision", L"Ya tienes dos fondos comprobándose. Espera a que se publique alguno.", L"You already have two wallpapers being checked. Wait until one is published."},
        {"repetido", L"Ese fondo ya está en la galería.", L"That wallpaper is already in the gallery."}, {"grande", L"Pesa demasiado.", L"It is too large."}, {"huella", L"El archivo no ha llegado bien. Prueba otra vez.", L"The file did not arrive intact. Try again."}, {"contenido", L"El servidor no admite ese archivo.", L"The server does not accept that file."}, {"datos_ocultos", L"La imagen lleva datos ocultos y no se ha subido.", L"The picture has hidden data and was not uploaded."},
        {"contenido_sexual", L"No se ha publicado: la comprobación automática ve contenido sexual.", L"Not published: the automatic check sees sexual content."}, {"contenido_violento", L"No se ha publicado: la comprobación automática ve violencia fuerte.", L"Not published: the automatic check sees strong violence."}, {"contenido_odio", L"No se ha publicado: la comprobación automática ve símbolos o mensajes de odio.", L"Not published: the automatic check sees hate symbols or messages."}, {"contenido_publicidad", L"No se ha publicado: la comprobación automática ve publicidad.", L"Not published: the automatic check sees advertising."},
        {"sonido_molesto", L"No se ha publicado: su sonido es ruido muy fuerte. Súbelo sin sonido.", L"Not published: its sound is very loud noise. Upload it without sound."}, {"contenido_prohibido", L"Esa foto no se admite. Elige otra.", L"That picture is not allowed. Choose another."}, {"vetado", L"Ese fondo ya se rechazó y no se puede volver a subir.", L"That wallpaper was already rejected and can't be uploaded again."}, {"denuncias", L"Oculto mientras se comprueba otra vez, porque lo han denunciado. Es automático.", L"Hidden while it is checked again, because it was reported. This is automatic."}, {"sin_comprobar", L"No se pudo comprobar a tiempo. Puedes subirlo otra vez.", L"It could not be checked in time. You can upload it again."},
        {"video_largo", L"Ese vídeo dura demasiado: el máximo son tres minutos.", L"That video is too long: the limit is three minutes."}, {"video_irregular", L"Ese vídeo no se puede comprobar entero. Prueba con otro.", L"That video can't be checked in full. Try another."}, {"miniatura_distinta", L"La miniatura no se corresponde con el fondo.", L"The thumbnail does not match the wallpaper."}, {"sin_espacio", L"La galería está llena ahora mismo.", L"The gallery is full right now."}, {"contrasena", L"No se pudo preparar la contraseña en este PC.", L"The password could not be prepared on this PC."}, {"imagen", L"Esa imagen no se puede leer.", L"That picture can't be read."}, {"duda", L"Se cortó la conexión al final y no se sabe si llegó a subirse. Míralo en «Mis fondos» antes de repetir.", L"The connection dropped at the end and it is not known if it was uploaded. Check \"My wallpapers\" before trying again."}, {"preparar", L"No se pudo preparar la copia del fondo.", L"The copy of the wallpaper could not be prepared."}, {"cancelado", L"Cancelado.", L"Cancelled."},
        {"nube_sin", L"Guardar en tu cuenta todavía no está disponible.", L"Saving to your account is not available yet."}, {"nube_apagada", L"Guardar en tu cuenta está desactivado.", L"Saving to your account is turned off."}, {"nube_llave", L"Escribe tu contraseña para abrir en este PC lo que guardas en tu cuenta.", L"Type your password to open on this PC what you keep in your account."}, {"nube_codigo", L"Cambiaste la contraseña desde una versión antigua. Escribe tu código de recuperación para abrir lo que guardas en tu cuenta.", L"You changed the password from an old version. Type your recovery code to open what you keep in your account."}, {"recuperacion", L"Ese código de recuperación no es correcto.", L"That recovery code is not correct."},
        {"nube_rota", L"Lo guardado en tu cuenta no se puede abrir. En este PC no se ha tocado nada.", L"What is saved in your account can't be opened. Nothing was changed on this PC."}, {"nube_vieja", L"El servidor ha dado una copia más antigua que la última que se vio aquí. En este PC no se ha tocado nada.", L"The server offered an older copy than the last one seen here. Nothing was changed on this PC."}, {"nube_menos", L"En este PC faltan muchos de los fondos que tienes guardados en tu cuenta. No se ha borrado ninguno.", L"Many of the wallpapers saved in your account are missing on this PC. None was deleted."}, {"version", L"Otro PC ha guardado cambios después. Hay que juntarlos antes.", L"Another PC saved changes later. They have to be joined first."}, {"limite_nube", L"No caben todos tus fondos en tu cuenta. Los ajustes sí se han guardado.", L"Not all your wallpapers fit in your account. The settings were saved."}, {"archivo", L"No se puede leer uno de tus fondos.", L"One of your wallpapers can't be read."}, {"disco", L"No queda sitio en este PC o no se puede escribir en él.", L"This PC has no space left or can't be written to."}};
    if (!f) return L""; if (f.code == "demasiados") return Tr(L"Demasiadas peticiones seguidas.", L"Too many requests in a row.") + later(); if (f.code == "limite_subida") return Tr(L"De momento no puedes subir más: es un fondo por hora, y tres al día la primera semana.", L"You can't upload more for now: one wallpaper per hour, and three a day in the first week.") + later(); if (f.code == "saturado") return Tr(L"Ahora mismo no se puede comprobar. Inténtalo en unos minutos.", L"It can't be checked right now. Try again in a few minutes.");
    if (f.code == "contenido" && f.field == "sonido") return Tr(L"El servidor no admite su sonido. Súbelo sin sonido.", L"The server does not accept its sound. Upload it without sound."); if (f.code == "contenido" && f.field == "miniatura") return Tr(L"El servidor no admite su miniatura. Cambia la imagen y prueba otra vez.", L"The server does not accept its thumbnail. Change the picture and try again.");
    if (f.code == "texto_prohibido") { auto what = f.field == "usuario" ? Tr(L"Ese nombre de usuario", L"That user name") : f.field == "nombre" ? Tr(L"Ese nombre", L"That name") : f.field == "titulo" ? Tr(L"Ese título", L"That title") : f.field == "texto" ? Tr(L"Esa reseña", L"That review") : Tr(L"El título o algún texto del fondo", L"The title or some text in the wallpaper"); return std::wstring(what) + Tr(L" lleva palabras o direcciones que no se admiten.", L" has words or addresses that are not allowed."); }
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
namespace Web {
Fault SaltOf(const std::wstring& user, std::string& salt, int& rounds) {
    Json j; if (auto f = Ask(L"POST", L"/v1/sal", Body().Add("usuario", user).End(), j, false)) return f; rounds = (int)j["vueltas"].whole(0, 1 << 30); salt = j["sal"].text; return !OnlyHex(salt, 32) || rounds < kRounds || rounds > 5000000 ? Fault{"servidor"} : Fault{};      // menos vueltas de las nuestras sería alguien intentando abaratar la contraseña
}
static Fault KeyOf(const std::wstring& user, const std::wstring& pass, std::string& key) { std::string salt; int rounds; if (auto f = SaltOf(user, salt, rounds)) return f; key = Stretch(pass, salt, rounds); return key.empty() ? Fault{"contrasena"} : Fault{}; }
Fault MyKey(const std::wstring& pass, std::string& key) { auto u = CloudUser(); return u.empty() ? Fault{"sesion"} : KeyOf(u, pass, key); }
}
Fault CloudEnter(const std::wstring& user, const std::wstring& pass, const std::wstring& code) {
    std::string key; if (auto f = KeyOf(user, pass, key)) return f; Json j; auto f = Ask(L"POST", L"/v1/entrar", Body().Add("usuario", user).Add("clave", key).Code(code).End(), j, false); Wipe(key); if (!f) f = Opened(j, user); if (!f) VaultOpen(pass, L""); return f;      // con la contraseña a mano, la nube se abre sola; si no se puede, ya se pedirá
}
Fault CloudRecover(const std::wstring& user, const std::wstring& recovery, const std::wstring& pass, const std::wstring& code, std::wstring& fresh) {
    auto salt = Salt(), key = Stretch(pass, salt, kRounds); if (key.empty()) return {"contrasena"}; Body b; b.Add("usuario", user).Add("recuperacion", VaultProof(user, recovery)).Add("sal", salt).Add("clave", key).Code(code); VaultMove m; if (auto f = VaultRecover(user, recovery, pass, salt, m)) { Wipe(key); return f; }
    if (!m.code.empty()) b.Add("recuperacion_nueva", VaultProof(user, m.code)).Add("llave_clave", m.pass).Add("llave_codigo", m.byCode); Json j; auto f = Ask(L"POST", L"/v1/recuperar", b.End(), j, false, nullptr, 30); Wipe(key);
    if (f.code == "red" && VaultLanded(user, m.code)) { fresh = m.code; CloudEnter(user, pass, L""); return {}; }      // se perdió la respuesta, pero el cambio está hecho: lo que no puede perderse es el código nuevo
    if (f) return f; fresh = m.code.empty() ? Tidy(Wide(j["recuperacion"].text), 60) : m.code; f = Opened(j, user); if (!f) VaultOpen(pass, L""); return f;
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
    std::string was; if (auto f = MyKey(now, was)) return f; auto salt = Salt(), key = Stretch(pass, salt, kRounds); if (key.empty()) return {"contrasena"}; Body b; b.Add("actual", was).Add("sal", salt).Add("clave", key).Code(code); VaultMove m; VaultRepass(now, pass, salt, m); if (!m.pass.empty()) b.Add("llave_clave", m.pass); auto f = Ask(L"POST", L"/v1/clave", b.End()); Wipe(was); Wipe(key); return f;
}
static Fault WithKey(const wchar_t* path, const std::wstring& pass, const std::wstring& code, Json& j) { std::string key; if (auto f = MyKey(pass, key)) return f; auto f = Ask(L"POST", path, Body().Add("clave", key).Code(code).End(), j, true); Wipe(key); return f; }
static std::vector<std::wstring> Codes(const Json& j) { std::vector<std::wstring> v; for (auto& c : j["codigos"].list) if (!c.text.empty() && v.size() < 20) v.push_back(Tidy(Wide(c.text), 30)); return v; }
Fault CloudFreshCode(const std::wstring& pass, const std::wstring& code, std::wstring& recovery) {
    std::string key; if (auto f = MyKey(pass, key)) return f; auto user = CloudUser(); Body b; b.Add("clave", key).Code(code); Wipe(key); VaultMove m; VaultRecode(pass, m); if (!m.code.empty()) b.Add("recuperacion_nueva", VaultProof(user, m.code)).Add("llave_codigo", m.byCode);
    Json j; auto f = Ask(L"POST", L"/v1/recuperacion", b.End(), j, true); if (f.code == "red" && VaultLanded(user, m.code)) f = {}; if (!f) recovery = m.code.empty() ? Tidy(Wide(j["recuperacion"].text), 60) : m.code; return f;
}
Fault CloudTwoStart(const std::wstring& pass, std::wstring& secret, std::wstring& link) { Json j; auto f = WithKey(L"/v1/dos-pasos/empezar", pass, L"", j); if (f) return f; secret = Wide(j["secreto"].text); link = Wide(j["otpauth"].text); return secret.empty() || secret.size() > 128 || secret.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ234567") != secret.npos || link.rfind(L"otpauth://totp/", 0) || link.size() > 400 ? Fault{"servidor"} : Fault{}; }
Fault CloudTwoOn(const std::wstring& code, std::vector<std::wstring>& spare) { Json j; auto f = Ask(L"POST", L"/v1/dos-pasos/activar", Body().Code(code).End(), j, true); if (!f) spare = Codes(j); return f; }
Fault CloudTwoOff(const std::wstring& pass, const std::wstring& code) { Json j; return WithKey(L"/v1/dos-pasos/quitar", pass, code, j); }
Fault CloudTwoSpare(const std::wstring& pass, const std::wstring& code, std::vector<std::wstring>& spare) { Json j; auto f = WithKey(L"/v1/dos-pasos/codigos", pass, code, j); if (!f) spare = Codes(j); return f; }
Fault CloudErase(const std::wstring& pass, const std::wstring& code) { Json j; auto user = CloudUser(); auto f = WithKey(L"/v1/yo/borrar", pass, code, j); if (!f) { KeepSession("", 0, L""); VaultForget(user, true); } return f; }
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
    s.soundBytes = (ULONGLONG)j["sonido_bytes"].whole(0, 60000000); s.soundSha = j["sonido_sha256"].text; s.votes = (int)j["votos"].whole(0, 1 << 30); s.reviews = (int)j["resenas"].whole(0, 1 << 30); s.stars = float(std::clamp(j["nota"].number, 0., 5.)); s.house = j["casa"].flag; s.net = !s.house; s.voted = j["mi_voto"].flag || j["mi_voto"].number > 0; s.myStars = (int)j["mi_resena"]["estrellas"].whole(0, 5); s.myText = Tidy(Wide(j["mi_resena"]["texto"].text), 500); s.photo = Wide(j["foto"].text); if (!GoodName(s.photo)) s.photo.clear(); s.state = Tidy(Wide(j["estado"].text), 12); s.reason = Tidy(Wide(j["motivo"].text), 200); if (auto& m = j["motivo"].text; !m.empty() && m.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == m.npos && FaultSaid({m}) != FaultSaid({"?"})) s.reason = FaultSaid({m});      // un código, si lo decidió la comprobación automática
    return !s.title.empty() && s.bytes && s.thumbBytes && OnlyHex(s.sha, 64) && OnlyHex(s.thumbSha, 64) && (!s.soundBytes || OnlyHex(s.soundSha, 64));
}
static void Cards(const Json& list, std::vector<Shared>& out) { for (auto& j : list.list) if (Shared s; Card(j, s)) out.push_back(std::move(s)); }
static Review Said(const Json& j) { Review r; r.id = Wide(j["id"].text); if (j["id"].kind == Json::NUMBER) r.id = std::to_wstring(j["id"].whole(0, 1ll << 50)); r.user = Tidy(Wide(j["usuario"].text), 20); r.author = Tidy(Wide(j["autor"].text), 40); if (r.author.empty()) r.author = r.user; r.photo = Wide(j["foto"].text); if (!GoodName(r.photo)) r.photo.clear(); r.text = Tidy(Wide(j["texto"].text), 500); r.date = Tidy(Wide(j["fecha"].text), 10); r.stars = (int)j["estrellas"].whole(0, 5); return r; }
static bool GoodReview(const std::wstring& id) { return !id.empty() && id.size() < 64 && std::all_of(id.begin(), id.end(), [](wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-'; }); }
static std::wstring At(const std::wstring& id, const wchar_t* tail = L"") { return L"/v1/fondos/" + id + tail; }
Fault CloudList(const Seek& q, int page, std::vector<Shared>& out, bool& more) {
    static const wchar_t* const sorts[] = {L"recientes", L"votos", L"nota", L"ligeros"}; std::wstring p = L"/v1/fondos?orden=" + std::wstring(sorts[std::clamp(q.sort, 0, 3)]) + L"&pagina=" + std::to_wstring(page); auto add = [&](const wchar_t* k, const std::wstring& v) { if (!v.empty()) p += std::wstring(L"&") + k + L"=" + Wide(Escape(v)); }; add(L"texto", q.text.substr(0, 60)); add(L"categoria", q.tag); add(L"tipo", q.kind); if (q.author == L":casa") add(L"casa", L"si"); else add(L"autor", q.author); add(L"licencia", q.license); add(L"calidad", q.high >= 2160 ? L"4k" : q.high >= 1440 ? L"2k" : q.high ? L"hd" : L""); add(L"sonido", q.sound == 1 ? L"si" : q.sound == 2 ? L"no" : L""); if (q.stars) add(L"estrellas", std::to_wstring(q.stars)); if (q.days) add(L"dias", std::to_wstring(q.days));
    Json j; if (auto f = Ask(L"GET", p, "", j, CloudIn())) { if (f.code != "sesion") return f; if (auto g = Ask(L"GET", p, "", j, false)) return g; } Cards(j["fondos"], out); more = j["mas"].flag; return {};      // con la sesión caducada se ve igual, solo que sin saber qué se ha votado
}
Fault CloudMakers(const std::wstring& text, std::vector<Maker>& out) { Json j; if (auto f = Ask(L"GET", L"/v1/autores" + (text.empty() ? std::wstring() : L"?texto=" + Wide(Escape(text.substr(0, 40)))), "", j, false)) return f; for (auto& a : j["autores"].list) if (Maker m{Tidy(Wide(a["usuario"].text), 20), Tidy(Wide(a["nombre"].text), 40), (int)a["fondos"].whole(0, 1 << 20)}; !m.user.empty() && out.size() < 20) { if (m.name.empty()) m.name = m.user; out.push_back(m); } return {}; }
Fault CloudMine(std::vector<Shared>& out) { Json j; auto f = Ask(L"GET", L"/v1/yo/fondos", "", j, true); if (!f) Cards(j["fondos"], out); return f; }
Fault CloudVote(const std::wstring& id, bool up, int& votes) { if (!GoodName(id)) return {"datos"}; Json j; auto f = Ask(up ? L"PUT" : L"DELETE", At(id, L"/voto"), "", j, true); if (!f) votes = (int)j["votos"].whole(0, 1 << 30); return f; }
Fault CloudReviews(const std::wstring& id, int page, std::vector<Review>& out, bool& more) { if (!GoodName(id)) return {"datos"}; Json j; auto f = Ask(L"GET", At(id, L"/resenas?pagina=") + std::to_wstring(page), "", j, false); if (f) return f; for (auto& r : j["resenas"].list) if (out.size() < 500) if (auto s = Said(r); s.stars && GoodReview(s.id)) out.push_back(s); more = j["mas"].flag; return f; }
Fault CloudReview(const std::wstring& id, int stars, const std::wstring& text) { if (!GoodName(id)) return {"datos"}; return stars ? Ask(L"PUT", At(id, L"/resena"), Body().Raw("estrellas", std::to_string(std::clamp(stars, 1, 5))).Add("texto", Tidy(text, 500)).End()) : Ask(L"DELETE", At(id, L"/resena"), ""); }
Fault CloudReport(const std::wstring& id, bool review, int why, const std::wstring& text) { static const char* const all[] = {"derechos", "inapropiado", "enganoso", "otro"}; if (review ? !GoodReview(id) : !GoodName(id)) return {"datos"}; return Ask(L"POST", (review ? L"/v1/resenas/" : L"/v1/fondos/") + id + L"/denuncia", Body().Add("motivo", std::string(all[std::clamp(why, 0, 3)])).Add("texto", Tidy(text, 500)).End()); }
Fault CloudDrop(const std::wstring& id) { return GoodName(id) ? Ask(L"DELETE", At(id), "") : Fault{"datos"}; }

static std::string TagList(const std::wstring& tags) { std::string r = "["; for (size_t i = 0; i < tags.size();) { auto e = std::min(tags.find(L',', i), tags.size()); if (e > i) r += (r.size() > 1 ? "," : "") + Json::Quote(Utf8(tags.substr(i, e - i))); i = e + 1; } return r + "]"; }
Fault CloudEdit(const std::wstring& id, const std::wstring& title, const std::wstring& tags) { return GoodName(id) ? Ask(L"PATCH", At(id), Body().Add("titulo", Tidy(title, 60)).Raw("categorias", TagList(tags)).End()) : Fault{"datos"}; }

// ---------- Subir ----------
Fault CloudUpload(const Upload& u, std::wstring& state, std::wstring& born, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error) {
    auto halted = [&] { return cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0; }; Me me; if (auto f = ReadMe(me)) return f; if (auto left = me.next - _time64(nullptr); left > 0) return {"limite_subida", "", (int)std::min(left, 7200ll)};      // antes de preparar nada
    Shared s; auto base = CloudReady(u, s, fn, ctx, cancel, error); if (base.empty()) return {"preparar"}; struct Tidy_ { std::wstring f; ~Tidy_() { DropTemp(f); } } tidy{base}; if (fn) fn(STEP_UPLOAD, ctx);
    auto file = [](ULONGLONG n, const std::string& sha) { return Body().Raw("bytes", std::to_string(n)).Add("sha256", sha).End(); };
    Body b; b.Add("tipo", s.kind).Add("titulo", s.title).Raw("categorias", TagList(s.tag)).Add("licencia", s.license).Raw("es_mio", "true").Raw("ancho", std::to_string(s.w)).Raw("alto", std::to_string(s.h)).Raw("segundos", std::to_string(s.seconds)).Raw("archivo", file(s.bytes, s.sha)).Raw("miniatura", file(s.thumbBytes, s.thumbSha)); if (s.soundBytes) b.Raw("sonido", file(s.soundBytes, s.soundSha));
    Json j; if (auto f = Ask(L"POST", L"/v1/subidas", b.End(), j, true, cancel, 30)) return halted() ? Fault{"cancelado"} : f; auto id = Wide(j["subida"].text); auto piece = (DWORD)j["trozo"].whole(0, 4 << 20); if (!GoodReview(id) || piece < 65536) return {"servidor"}; auto path = L"/v1/subidas/" + id;
    auto stop = [&](Fault f) { bool h = halted(); Ask(L"DELETE", path, ""); return h ? Fault{"cancelado"} : f; };      // nada a medias arriba
    // Varios trozos a la vez: cada uno abre su propia conexión, y de uno en uno casi todo el tiempo se iría en saludar al servidor.
    struct Piece { const wchar_t* name; const std::wstring* file; ULONGLONG at; DWORD size; int n; }; const std::wstring files[] = {base + L".mini.jpg", base + KindTail(s.kind), base + L".m4a"}; static const wchar_t* const names[] = {L"miniatura", L"archivo", L"sonido"}; const ULONGLONG sizes[] = {s.thumbBytes, s.bytes, s.soundBytes};
    struct Load { std::vector<Piece> all; std::wstring path; HANDLE cancel; LONG next = 0; LONG64 sent = 0, total = 0; SRWLOCK lock = SRWLOCK_INIT; Fault f; ProgressFn fn; void* ctx; } load; load.path = path; load.cancel = cancel; load.fn = fn; load.ctx = ctx;
    for (int k = 0; k < 3; k++) for (ULONGLONG at = 0; at < sizes[k]; at += piece) { auto n = (DWORD)std::min<ULONGLONG>(piece, sizes[k] - at); load.all.push_back({names[k], &files[k], at, n, int(at / piece)}); load.total += n; }
    auto work = [](void* p) -> DWORD {
        auto& l = *(Load*)p; std::string buf; for (;;) {
            LONG i = InterlockedIncrement(&l.next) - 1; if (i >= (LONG)l.all.size()) return 0; auto& c = l.all[i]; Fault f; auto halted = [&] { return l.cancel && WaitForSingleObject(l.cancel, 0) == WAIT_OBJECT_0; };
            buf.resize(c.size); DWORD n = 0; LARGE_INTEGER to; to.QuadPart = LONGLONG(c.at); HANDLE h = CreateFileW(c.file->c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); bool ok = h != INVALID_HANDLE_VALUE && SetFilePointerEx(h, to, nullptr, FILE_BEGIN) && ReadFile(h, buf.data(), c.size, &n, nullptr) && n == c.size; if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            if (!ok) f = {"huella"}; else for (int k = 0; k < 5; k++) { Json r; f = Ask(L"PUT", l.path + L"/" + c.name + L"/" + std::to_wstring(c.n), buf, r, true, l.cancel, 120, L"application/octet-stream"); if (!f || halted() || (f.code != "red" && f.code != "servidor" && f.code != "saturado" && f.code != "demasiados")) break; DWORD rest = std::max(f.wait, 1 << k) * 1000; if (!l.cancel) Sleep(rest); else if (WaitForSingleObject(l.cancel, rest) == WAIT_OBJECT_0) break; }      // repetir un trozo es inofensivo
            AcquireSRWLockExclusive(&l.lock); if (f) { if (!l.f) l.f = f; l.next = (LONG)l.all.size(); } else { l.sent += c.size; if (l.fn) l.fn(int(l.sent * 99 / l.total), l.ctx); } ReleaseSRWLockExclusive(&l.lock); if (f) return 0;      // si uno falla del todo, los demás no siguen
        }
    };
    HANDLE hands[3]; int count = 0; for (auto& h : hands) if (HANDLE t = CreateThread(nullptr, 0, work, &load, 0, nullptr); t) { h = t; count++; } else break; work(&load); for (int k = 0; k < count; k++) { WaitForSingleObject(hands[k], INFINITE); CloseHandle(hands[k]); } if (load.f || halted()) return stop(load.f);
     Json r; auto f = Ask(L"POST", path + L"/terminar", "{}", r, true, nullptr, 90); if (f.code == "red") { Sleep(1500); f = Ask(L"POST", path + L"/terminar", "{}", r, true, nullptr, 90); if (f.code == "no_existe") return {"duda"}; }      // si se perdió la respuesta, puede que ya esté hecho
    if (f) return f.code == "red" ? Fault{"duda"} : stop(f); state = Tidy(Wide(r["estado"].text), 12); born = Wide(r["id"].text); if (!GoodName(born)) born.clear(); return {};
}

// ---------- Para quien lleva la galería ----------
Fault CloudQueue(Queue& q) {
    Json j; if (auto f = Ask(L"GET", L"/v1/admin/cola", "", j, true)) return f; static const struct { const char* code; const wchar_t *es, *en; } whys[] = {{"derechos", L"no es suyo", L"not theirs"}, {"inapropiado", L"inapropiado", L"inappropriate"}, {"enganoso", L"engañoso", L"misleading"}, {"otro", L"otro motivo", L"other"}};
    for (auto& c : j["fondos"].list) { Shared s; if (!Card(c, s)) continue; if (s.state.empty()) s.state = L"revision"; s.reason.clear(); for (auto& d : c["denuncias"].list) { for (auto& w : whys) if (d["motivo"].text == w.code) s.reason += (s.reason.empty() ? L"" : L" · ") + std::wstring(Tr(w.es, w.en)); if (auto t = Tidy(Wide(d["texto"].text), 120); !t.empty()) s.reason += L": " + t; } q.items.push_back(s); }
    for (auto& c : j["resenas"].list) if (auto r = Said(c); GoodReview(r.id)) q.reviews.push_back(r); return {};
}
Fault CloudJudge(const std::wstring& id, bool review, bool good, const std::wstring& why) { if (review ? !GoodReview(id) : !GoodName(id)) return {"datos"}; Body b; b.Add("accion", std::string(good ? "publicar" : review ? "borrar" : "rechazar")); if (!why.empty()) b.Add("motivo", Tidy(why, 200)); return Ask(L"POST", (review ? L"/v1/admin/resenas/" : L"/v1/admin/fondos/") + id, b.End()); }
Fault CloudBan(const std::wstring& user, bool on) { if (user.empty() || user.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789_") != user.npos) return {"datos"}; return Ask(L"POST", L"/v1/admin/usuarios/" + user, Body().Add("accion", std::string(on ? "bloquear" : "desbloquear")).End()); }

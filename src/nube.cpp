// La nube: guarda en la cuenta los ajustes y los fondos propios, cifrados aquí. El servidor recibe bloques que no puede leer ni cambiar sin que se note.
// La llave se crea en el PC y viaja envuelta con la contraseña y con el código de recuperación. En el PC la guarda Windows, cifrada para este usuario, y se olvida al salir de la cuenta.
// Nada de este PC se borra ni se cambia desde aquí, y nada de la nube se borra porque falte aquí, salvo lo que este PC tuvo y ya no tiene.
#include "web.h"
#include "nube.h"
#include <bcrypt.h>
#include <wincrypt.h>
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#ifndef BCRYPT_AES_GCM_ALG_HANDLE
#define BCRYPT_AES_GCM_ALG_HANDLE ((BCRYPT_ALG_HANDLE)0x1e1)      // falta en algunas cabeceras; está en Windows desde la versión 10
#endif
using namespace Web;
// Los tipos propios van en un namespace sin nombre: si otro .cpp tiene uno que se llama igual (Item, Turn, Meter), el enlazador mezcla sus funciones y se estropea la memoria.

static const size_t kSeal = 28, kCopy = 256 << 10; static const DWORD kPiece = (1 << 20) - DWORD(kSeal);      // 12 al azar y 16 de comprobación por bloque

// ---------- Cifrado ----------
static std::string Mac(const std::string& key, const std::string& text) { BYTE d[32]; return BCryptHash(BCRYPT_HMAC_SHA256_ALG_HANDLE, (PUCHAR)key.data(), (ULONG)key.size(), (PUCHAR)text.data(), (ULONG)text.size(), d, sizeof d) ? "" : std::string((char*)d, sizeof d); }
static std::string HexOf(const std::string& s) { return Hex((const BYTE*)s.data(), s.size()); }
static std::string FromHex(const std::string& s) { std::vector<BYTE> v; return Bytes(s, v) ? std::string((char*)v.data(), v.size()) : ""; }
static std::string Chance(size_t n) { std::string s(n, 0); return BCryptGenRandom(nullptr, (PUCHAR)s.data(), (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) ? "" : s; }
static bool Gcm(bool lock, const std::string& key, const char* nonce, const std::string& about, const char* in, size_t n, char* out, char* tag) {
    if (key.size() != 32) return false; BCRYPT_KEY_HANDLE k = nullptr; if (BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE, &k, nullptr, 0, (PUCHAR)key.data(), 32, 0)) return false;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO i; BCRYPT_INIT_AUTH_MODE_INFO(i); i.pbNonce = (PUCHAR)nonce; i.cbNonce = 12; i.pbAuthData = (PUCHAR)about.data(); i.cbAuthData = (ULONG)about.size(); i.pbTag = (PUCHAR)tag; i.cbTag = 16; ULONG m = 0;
    bool ok = !(lock ? BCryptEncrypt : BCryptDecrypt)(k, (PUCHAR)in, (ULONG)n, &i, nullptr, 0, (PUCHAR)out, (ULONG)n, &m, 0) && m == n; BCryptDestroyKey(k); return ok;
}
static std::string LockWith(const std::string& nonce, const std::string& key, const std::string& about, const std::string& plain) { if (nonce.size() != 12 || plain.empty()) return ""; std::string r(plain.size() + kSeal, 0); memcpy(r.data(), nonce.data(), 12); return Gcm(true, key, r.data(), about, plain.data(), plain.size(), r.data() + 12, r.data() + 12 + plain.size()) ? r : ""; }
static std::string Lock_(const std::string& key, const std::string& about, const std::string& plain) { return LockWith(Chance(12), key, about, plain); }      // el número al azar es nuevo cada vez: repetirlo rompería el cifrado
static std::string Unlock_(const std::string& key, const std::string& about, const std::string& box) { if (box.size() <= kSeal) return ""; std::string r(box.size() - kSeal, 0), tag = box.substr(box.size() - 16); return Gcm(false, key, box.data(), about, box.data() + 12, r.size(), r.data(), tag.data()) ? r : ""; }

static std::string PassKey(const std::wstring& pass, const std::string& salt) { auto h = Stretch(pass, salt + "6c772d6e75626531", kRounds), k = FromHex(h); Wipe(h); return k; }      // otra sal que la de entrar: lo que recibe el servidor no sirve para abrir nada
static std::string CodeOf(const std::wstring& typed) { std::string s; for (auto c : typed) if (c != L'-' && c != L' ' && c != L'\t') s += c < 128 ? (char)toupper(c) : '?'; return s; }
static bool Ours(const std::string& code) { return code.size() == 30 && code.find_first_not_of("23456789ABCDEFGHJKLMNPQRSTUVWXYZ") == code.npos; }
static std::string CodeKey(const std::wstring& code, const std::string& user) { auto c = CodeOf(code), k = Mac(c, "lw-nube1 llave|" + user); Wipe(c); return k; }
static std::string WrapAbout(const std::string& user, const char* how) { return "lw-nube1|" + user + "|llave|" + how; }
static std::string WrapPass(const std::string& vault, const std::wstring& pass, const std::string& salt, const std::string& user) { auto k = PassKey(pass, salt); auto r = k.empty() ? "" : HexOf(Lock_(k, WrapAbout(user, "clave"), vault)); Wipe(k); return r; }
static std::string WrapCode(const std::string& vault, const std::wstring& code, const std::string& user) { auto k = CodeKey(code, user); auto r = HexOf(Lock_(k, WrapAbout(user, "codigo"), vault)); Wipe(k); return r; }
static std::string Unwrap(const std::string& wrapped, std::string key, const std::string& user, const char* how) { auto v = Unlock_(key, WrapAbout(user, how), FromHex(wrapped)); Wipe(key); return v.size() == 32 ? v : ""; }

std::wstring VaultCode() {
    static const char all[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ"; static_assert(sizeof all == 33); auto r = Chance(30); std::wstring s; if (r.empty()) return s; for (size_t k = 0; k < r.size(); k++) { if (k && k % 5 == 0) s += L'-'; s += wchar_t(all[(BYTE)r[k] & 31]); } Wipe(r); return s;
}
std::string VaultProof(const std::wstring& user, const std::wstring& recovery) { auto c = CodeOf(recovery); auto r = Ours(c) ? HexOf(Mac(c, "lw-nube1 recuperar|" + Utf8(user))) : Utf8(recovery); Wipe(c); return r; }

// ---------- Lo que recuerda este PC de cada cuenta ----------
namespace { struct Memory { std::string key, mark, seal[2]; long long joined = 0, seen = 0; std::set<std::string> had; ~Memory() { Wipe(key); } }; }      // mark: de qué llave son joined y had; seal: las envolturas con las que se sabe que esa llave es la buena; seen: la copia más alta que ha enseñado el servidor; had: los fondos que este PC ha tenido guardados
static SRWLOCK Disk = SRWLOCK_INIT, Work = SRWLOCK_INIT;
static bool GoodUser(const std::wstring& u) { return !u.empty() && u.size() <= 20 && u.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789_") == u.npos; }
static std::wstring MemoryFile(const std::wstring& user) { return DataDir() + L"nube-" + user + L".dat"; }
static DATA_BLOB Seal() { static BYTE b[] = "Light Wallpapers: nube"; return {sizeof b, b}; }
static std::string Mark(const std::string& vault) { return HexOf(Mac(vault, "lw-nube1 marca")).substr(0, 32); }
static void Recall(const std::wstring& user, Memory& m) {
    AcquireSRWLockShared(&Disk); std::string b(1 << 17, 0); DWORD n = 0; HANDLE h = CreateFileW(MemoryFile(user).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); bool ok = h != INVALID_HANDLE_VALUE && ReadFile(h, b.data(), (DWORD)b.size(), &n, nullptr) && n; if (h != INVALID_HANDLE_VALUE) CloseHandle(h); ReleaseSRWLockShared(&Disk); if (!ok) return;
    DATA_BLOB in{n, (BYTE*)b.data()}, out{}, seal = Seal(); if (!CryptUnprotectData(&in, nullptr, &seal, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return; std::string s((char*)out.pbData, out.cbData); SecureZeroMemory(out.pbData, out.cbData); LocalFree(out.pbData); Json j;
    if (Json::Read(s, j)) { m.key = FromHex(j["llave"].text); if (m.key.size() != 32) Wipe(m.key); m.mark = j["marca"].text; m.seal[0] = j["clave"].text; m.seal[1] = j["codigo"].text; m.joined = j["junta"].whole(0, 1 << 30); m.seen = j["vista"].whole(0, 1 << 30); for (auto& c : j["tuvo"].list) if (OnlyHex(c.text, 32)) m.had.insert(c.text); } Wipe(s);
}
static void Put(const std::wstring& user, const Memory& m) {      // con el candado puesto
    std::string had = "["; for (auto& k : m.had) had += (had.size() > 1 ? ",\"" : "\"") + k + "\""; auto s = Body().Add("llave", HexOf(m.key)).Add("marca", m.mark).Add("clave", m.seal[0]).Add("codigo", m.seal[1]).Raw("junta", std::to_string(m.joined)).Raw("vista", std::to_string(m.seen)).Raw("tuvo", had + "]").End();
    DATA_BLOB in{(DWORD)s.size(), (BYTE*)s.data()}, out{}, seal = Seal(); if (CryptProtectData(&in, nullptr, &seal, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) { auto to = MemoryFile(user), half = to + L".nuevo"; HANDLE h = CreateFileW(half.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n = 0; if (h != INVALID_HANDLE_VALUE) { bool ok = WriteFile(h, out.pbData, out.cbData, &n, nullptr) && n == out.cbData; CloseHandle(h); if (!ok || !MoveFileExW(half.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) DeleteFileW(half.c_str()); } LocalFree(out.pbData); } Wipe(s);
}
static void Store(const std::wstring& user, const Memory& m) { AcquireSRWLockExclusive(&Disk); if (CloudUser() == user) Put(user, m); ReleaseSRWLockExclusive(&Disk); }      // si entretanto se ha salido de la cuenta, la llave no vuelve al disco
void VaultForget(const std::wstring& user, bool all) { if (!GoodUser(user)) return; if (all) { AcquireSRWLockExclusive(&Disk); DeleteFileW(MemoryFile(user).c_str()); ReleaseSRWLockExclusive(&Disk); return; } Memory m; Recall(user, m); if (m.key.empty()) return; Wipe(m.key); AcquireSRWLockExclusive(&Disk); Put(user, m); ReleaseSRWLockExclusive(&Disk); }

// ---------- Estado ----------
static bool Halted(HANDLE cancel) { return cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0; }
static Fault Again(HANDLE cancel, const std::function<Fault()>& once) {      // repetir cualquiera de estas peticiones es inofensivo. Una espera larga no se hace aquí: se cuenta
    for (int k = 0;; k++) { auto f = once(); if (!f) return f; if (Halted(cancel)) return {"cancelado"}; if (k == 4 || f.wait > 20 || (f.code != "red" && f.code != "servidor" && f.code != "saturado" && f.code != "demasiados")) return f; DWORD rest = std::max(f.wait, 1 << k) * 1000; if (!cancel) Sleep(rest); else if (WaitForSingleObject(cancel, rest) == WAIT_OBJECT_0) return {"cancelado"}; }
}
namespace { struct State { bool on = false, stale[2] = {}; long long version = 0, changed = 0; ULONGLONG bytes = 0, most = 0; size_t many = 0; std::string wrap[2]; std::map<std::string, std::pair<ULONGLONG, bool>> files; }; }      // 0, la contraseña; 1, el código
static Fault See(State& s, bool often = false, HANDLE cancel = nullptr) {      // often: con paciencia, porque lo que sigue es largo
    Json j; auto once = [&] { return Ask(L"GET", L"/v1/nube", "", j, true, cancel); }; if (auto f = often ? Again(cancel, once) : once()) return f.code == "no_existe" ? Fault{"nube_sin"} : f; s = {}; s.on = j["activa"].flag; auto& m = j["maximo"]; s.most = (ULONGLONG)m["archivos"].whole(0, 1ll << 40); s.many = (size_t)m["cuantos"].whole(0, 5000); if (!s.on) return {};
    s.version = j["version"].whole(0, 1 << 30); s.changed = j["cambiado"].whole(0, 1ll << 50); s.bytes = (ULONGLONG)j["bytes"].whole(0, 1ll << 40); s.wrap[0] = j["llave_clave"].text; s.wrap[1] = j["llave_codigo"].text; s.stale[0] = j["renovar"]["clave"].flag; s.stale[1] = j["renovar"]["codigo"].flag; if (!OnlyHex(s.wrap[0], 120) || !OnlyHex(s.wrap[1], 120)) return {"servidor"};
    for (auto& a : j["archivos"].list) if (OnlyHex(a["id"].text, 32)) s.files[a["id"].text] = {(ULONGLONG)a["bytes"].whole(0, 1ll << 40), a["listo"].flag}; return {};
}
// ¿La llave de este PC sigue siendo la de la cuenta? Lo es mientras quede una de las dos envolturas que se comprobaron: empezar de cero en otro PC cambia las dos.
static bool Fits(const Memory& m, const State& s) { return !m.key.empty() && ((!m.seal[0].empty() && m.seal[0] == s.wrap[0]) || (!m.seal[1].empty() && m.seal[1] == s.wrap[1])); }
static void Adopt(Memory& m, const State& s, std::string vault) { auto mark = Mark(vault); if (mark != m.mark) { m.joined = m.seen = 0; m.had.clear(); m.mark = mark; } Wipe(m.key); m.key = std::move(vault); m.seal[0] = s.wrap[0]; m.seal[1] = s.wrap[1]; }
static Fault Begin(std::wstring& user, Memory& m, State& s, HANDLE cancel) {
    user = CloudUser(); if (!GoodUser(user)) return {"sesion"}; if (auto f = See(s, true, cancel)) return f; if (!s.on) return {"nube_apagada"}; Recall(user, m); if (!Fits(m, s)) return {"nube_llave"}; if (m.seal[0] != s.wrap[0] || m.seal[1] != s.wrap[1]) { m.seal[0] = s.wrap[0]; m.seal[1] = s.wrap[1]; Store(user, m); }
    return s.version < m.seen ? Fault{"nube_vieja"} : Fault{};
}
Fault VaultLook(Vault& v) {
    v = {}; State s; if (auto f = See(s)) return f; v.on = s.on; v.most = s.most; v.many = (int)s.many; if (!s.on) return {}; Memory m; Recall(CloudUser(), m); v.open = Fits(m, s); v.stale = s.stale[1]; v.version = s.version; v.changed = s.changed; v.bytes = s.bytes; v.count = (int)s.files.size(); if (m.mark.size()) v.joined = m.joined; return {};
}

// ---------- Encender, abrir y apagar ----------
namespace { struct Turn { bool in = false; explicit Turn(HANDLE cancel = nullptr) { for (;;) { if (TryAcquireSRWLockExclusive(&Work)) { in = true; return; } if (cancel ? WaitForSingleObject(cancel, 50) == WAIT_OBJECT_0 : (Sleep(50), false)) return; } } ~Turn() { if (in) ReleaseSRWLockExclusive(&Work); } }; }      // de una en una
Fault VaultOn(const std::wstring& pass, const std::wstring& code, const std::wstring& recovery, bool fresh) {
    Turn turn; auto user = CloudUser(); if (!GoodUser(user)) return {"sesion"}; if (auto c = CodeOf(recovery); !Ours(c)) return {"recuperacion"}; auto u = Utf8(user); std::string salt; int rounds; if (auto f = SaltOf(user, salt, rounds)) return f; auto key = Stretch(pass, salt, rounds); auto vault = Chance(32); State s; if (vault.size() == 32) { s.wrap[0] = WrapPass(vault, pass, salt, u); s.wrap[1] = WrapCode(vault, recovery, u); }
    if (key.empty() || s.wrap[0].size() != 120 || s.wrap[1].size() != 120) { Wipe(key); Wipe(vault); return {"contrasena"}; } Body b; b.Add("clave", key).Code(code).Add("llave_clave", s.wrap[0]).Add("llave_codigo", s.wrap[1]).Raw(fresh ? "de_cero" : "encender", "true").Add("recuperacion_nueva", VaultProof(user, recovery)); Wipe(key);
    Json j; auto f = Ask(L"PUT", L"/v1/nube/llave", b.End(), j, true, nullptr, 30); if (f.code == "red") { State now; if (!See(now) && now.on && now.wrap[0] == s.wrap[0]) f = {}; } if (f) { Wipe(vault); return f.code == "no_existe" ? Fault{"nube_sin"} : f; }      // si se perdió la respuesta, se mira si llegó
    Memory m; Recall(user, m); Adopt(m, s, std::move(vault)); Store(user, m); return {};
}
Fault VaultOff(const std::wstring& pass, const std::wstring& code) { Turn turn; auto user = CloudUser(); std::string key; if (auto f = MyKey(pass, key)) return f; Json j; auto f = Ask(L"POST", L"/v1/nube/borrar", Body().Add("clave", key).Code(code).End(), j, true, nullptr, 30); Wipe(key); if (f && f.code != "nube_apagada") return f; VaultForget(user, true); return {}; }
static Fault Rewrap(const std::wstring& user, const std::wstring& pass, const std::wstring& code, State& s, const std::string& vault) {      // que la contraseña de ahora vuelva a abrirla
    std::string salt; int rounds; if (auto f = SaltOf(user, salt, rounds)) return f; auto key = Stretch(pass, salt, rounds), w = WrapPass(vault, pass, salt, Utf8(user)); if (key.empty() || w.size() != 120) { Wipe(key); return {"contrasena"}; } Json j; auto f = Ask(L"PUT", L"/v1/nube/llave", Body().Add("clave", key).Code(code).Add("llave_clave", w).End(), j, true); Wipe(key); if (!f) { s.wrap[0] = w; s.stale[0] = false; } return f;
}
Fault VaultOpen(const std::wstring& pass, const std::wstring& code) {
    Turn turn; auto user = CloudUser(); if (!GoodUser(user)) return {"sesion"}; State s; if (auto f = See(s)) return f; if (!s.on) return {"nube_apagada"}; Memory m; Recall(user, m); std::string vault;
    if (s.stale[0]) { if (!Fits(m, s)) return {"nube_codigo"}; vault = m.key; if (auto f = Rewrap(user, pass, code, s, vault)) { Wipe(vault); return f; } }
    else { std::string salt; int rounds; if (auto f = SaltOf(user, salt, rounds)) return f; vault = Unwrap(s.wrap[0], PassKey(pass, salt), Utf8(user), "clave"); if (vault.empty()) return {"credenciales"}; }
    Adopt(m, s, std::move(vault)); Store(user, m); return {};
}
Fault VaultUnlock(const std::wstring& pass, const std::wstring& code, const std::wstring& recovery) {
    Turn turn; auto user = CloudUser(); if (!GoodUser(user)) return {"sesion"}; State s; if (auto f = See(s)) return f; if (!s.on) return {"nube_apagada"}; auto vault = Unwrap(s.wrap[1], CodeKey(recovery, Utf8(user)), Utf8(user), "codigo"); if (vault.empty()) return {"recuperacion"};
    if (auto f = Rewrap(user, pass, code, s, vault)) { Wipe(vault); return f; } Memory m; Recall(user, m); Adopt(m, s, std::move(vault)); Store(user, m); return {};
}

// ---------- Cambios de contraseña y de código ----------
static Fault Held(const std::wstring& pass, std::string& vault) {      // la llave, la tenga este PC o haya que sacarla con la contraseña de ahora
    auto user = CloudUser(); State s; if (auto f = See(s)) return f; if (!s.on) return {"nube_apagada"}; Memory m; Recall(user, m); if (Fits(m, s)) { vault = m.key; return {}; } if (s.stale[0]) return {"nube_codigo"}; std::string salt; int rounds; if (auto f = SaltOf(user, salt, rounds)) return f; vault = Unwrap(s.wrap[0], PassKey(pass, salt), Utf8(user), "clave"); return vault.empty() ? Fault{"credenciales"} : Fault{};
}
Fault VaultRepass(const std::wstring& now, const std::wstring& pass, const std::string& salt, VaultMove& m) { std::string vault; auto f = Held(now, vault); if (!f) m.pass = WrapPass(vault, pass, salt, Utf8(CloudUser())); Wipe(vault); return f; }
Fault VaultRecode(const std::wstring& pass, VaultMove& m) { std::string vault; auto f = Held(pass, vault); if (!f) { auto code = VaultCode(); auto w = WrapCode(vault, code, Utf8(CloudUser())); if (!code.empty() && w.size() == 120) { m.code = code; m.byCode = w; } } Wipe(vault); return f; }
Fault VaultRecover(const std::wstring& user, const std::wstring& recovery, const std::wstring& pass, const std::string& salt, VaultMove& m) {      // sin nube, o con un código de los antiguos, no hay nada que mover
    auto c = CodeOf(recovery); bool ours = Ours(c); Wipe(c); if (!ours) return {}; Json j; auto u = Utf8(user); if (auto f = Ask(L"POST", L"/v1/recuperar/llave", Body().Add("usuario", user).Add("recuperacion", VaultProof(user, recovery)).End(), j, false)) return f; if (!OnlyHex(j["llave_codigo"].text, 120)) return {};
    auto vault = Unwrap(j["llave_codigo"].text, CodeKey(recovery, u), u, "codigo"); if (vault.empty()) return {}; auto code = VaultCode(); auto a = WrapPass(vault, pass, salt, u), b = WrapCode(vault, code, u); Wipe(vault); if (code.empty() || a.size() != 120 || b.size() != 120) return {"contrasena"}; m.code = code; m.pass = a; m.byCode = b; return {};
}
bool VaultLanded(const std::wstring& user, const std::wstring& recovery) { if (recovery.empty()) return false; Json j; Sleep(1500); return !Ask(L"POST", L"/v1/recuperar/llave", Body().Add("usuario", user).Add("recuperacion", VaultProof(user, recovery)).End(), j, false); }

// ---------- Ir y venir ----------
static Fault Fetch_(const std::wstring& user, const std::wstring& path, std::string& out, size_t max, HANDLE cancel) {
    return Again(cancel, [&]() -> Fault { if (CloudUser() != user) return {"sesion"}; Call c{L"GET", path, CloudToken()}; c.seconds = 120; int s = CloudSend(c, out, max, cancel); Wipe(c.token); if (s == 200) return {}; Json j; Json::Read(out, j); return Failed(s, j); });
}
static Fault Crew(int count, const std::function<Fault(int)>& job) {      // varios a la vez, porque cada petición abre su propia conexión; si uno falla del todo, los demás no siguen
    struct All { const std::function<Fault(int)>* job; LONG count, next = 0; SRWLOCK lock = SRWLOCK_INIT; Fault f; } all{&job, count}; auto work = [](void* p) -> DWORD { auto& a = *(All*)p; for (;;) { LONG i = InterlockedIncrement(&a.next) - 1; if (i >= a.count) return 0; if (auto f = (*a.job)(i)) { AcquireSRWLockExclusive(&a.lock); if (!a.f) a.f = f; ReleaseSRWLockExclusive(&a.lock); InterlockedExchange(&a.next, a.count); return 0; } } };
    HANDLE hands[3]; int n = 0; for (int k = 0; k < std::min(3, count - 1); k++) if (HANDLE t = CreateThread(nullptr, 0, work, &all, 0, nullptr)) hands[n++] = t; work(&all); for (int k = 0; k < n; k++) { WaitForSingleObject(hands[k], INFINITE); CloseHandle(hands[k]); } return all.f;
}
namespace { struct Meter { ProgressFn fn; void* ctx; LONG64 total, sent = 0; int last = -1; SRWLOCK lock = SRWLOCK_INIT; void Add(ULONGLONG n) { AcquireSRWLockExclusive(&lock); sent += n; int p = total > 0 ? int(std::min<LONG64>(99, sent * 99 / total)) : 99; if (fn && p != last) fn(last = p, ctx); ReleaseSRWLockExclusive(&lock); } }; }

// ---------- Fondos ----------
namespace { struct Item { const VaultFile* from = nullptr; std::string key; ULONGLONG size = 0; HANDLE h = INVALID_HANDLE_VALUE; Item() = default; Item(Item&& o) noexcept : from(o.from), key(std::move(o.key)), size(o.size), h(std::exchange(o.h, INVALID_HANDLE_VALUE)) {} ~Item() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); } }; }      // abierto todo el rato: nadie lo cambia entre medirlo y subirlo
static ULONGLONG PiecesOf(ULONGLONG size) { return (size + kPiece - 1) / kPiece; } static ULONGLONG Boxed(ULONGLONG size) { return size + PiecesOf(size) * kSeal; }
static bool ReadAt(HANDLE h, ULONGLONG at, char* p, DWORD n) { OVERLAPPED o{}; o.Offset = DWORD(at); o.OffsetHigh = DWORD(at >> 32); DWORD m = 0; return ReadFile(h, p, n, &m, &o) && m == n; }
static bool WriteAt(HANDLE h, ULONGLONG at, const char* p, DWORD n) { OVERLAPPED o{}; o.Offset = DWORD(at); o.OffsetHigh = DWORD(at >> 32); DWORD m = 0; return WriteFile(h, p, n, &m, &o) && m == n; }
static std::string NameOf(const std::string& names, HANDLE h, ULONGLONG size, HANDLE cancel) {      // el mismo contenido da siempre el mismo nombre, y el servidor no puede saber cuál es
    BCRYPT_HASH_HANDLE g = nullptr; if (BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &g, nullptr, 0, nullptr, 0, 0)) return ""; std::vector<char> b(1 << 18); BYTE d[32]; bool ok = true; for (ULONGLONG at = 0; ok && at < size; at += b.size()) { auto n = (DWORD)std::min<ULONGLONG>(b.size(), size - at); ok = !Halted(cancel) && ReadAt(h, at, b.data(), n) && !BCryptHashData(g, (PUCHAR)b.data(), n, 0); } ok = !BCryptFinishHash(g, d, sizeof d, 0) && ok; BCryptDestroyHash(g); return ok ? HexOf(Mac(names, Hex(d, sizeof d))).substr(0, 32) : "";
}
static std::string FileAbout(const std::string& user, const std::string& key, ULONGLONG n, ULONGLONG of) { return "lw-nube1|" + user + "|archivo|" + key + "|" + std::to_string(n) + "|" + std::to_string(of); }
static std::wstring FilePath(const std::string& key) { return L"/v1/nube/archivos/" + Wide(key); }
static bool OpenItem(const VaultFile& f, const std::string& names, ULONGLONG most, Item& i, HANDLE cancel) {      // los que no caben de ninguna manera no se leen: se quedan sin nombre
    i.from = &f; i.h = CreateFileW(f.file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); LARGE_INTEGER z; if (i.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(i.h, &z)) return false; i.size = (ULONGLONG)z.QuadPart; if (i.size && Boxed(i.size) <= most) i.key = NameOf(names, i.h, i.size, cancel); return !i.size || Boxed(i.size) > most || !i.key.empty();
}

// ---------- La copia de los ajustes ----------
namespace { struct Entry { std::string key, id; ULONGLONG size = 0; bool operator==(const Entry& o) const { return key == o.key && id == o.id && size == o.size; } }; struct Paper { std::string text; std::vector<Entry> files; }; }
static std::string PaperAbout(const std::string& user, long long v) { return "lw-nube1|" + user + "|copia|" + std::to_string(v); }
static Fault ReadPaper(const std::wstring& user, const Memory& m, long long version, Paper& p, HANDLE cancel) {
    std::string box; if (auto f = Fetch_(user, L"/v1/nube/copia/" + std::to_wstring(version), box, kCopy, cancel)) return f; auto s = Unlock_(Mac(m.key, "lw-nube1 copia"), PaperAbout(Utf8(user), version), box); Json j; if (s.empty() || !Json::Read(s, j) || j["ajustes"].kind != Json::TEXT) return {"nube_rota"};
    p.text = j["ajustes"].text; for (auto& a : j["fondos"].list) if (Entry e{a["clave"].text, a["id"].text, (ULONGLONG)a["bytes"].whole(0, 1ll << 40)}; OnlyHex(e.key, 32) && e.size && p.files.size() < 5000) p.files.push_back(e); return {};
}
static Fault WritePaper(const std::wstring& user, Memory& m, State& s, const Paper& p, HANDLE cancel) {
    std::string list = "["; for (auto& e : p.files) list += (list.size() > 1 ? "," : "") + Body().Add("clave", e.key).Add("id", e.id).Raw("bytes", std::to_string(e.size)).End(); auto box = Lock_(Mac(m.key, "lw-nube1 copia"), PaperAbout(Utf8(user), s.version + 1), Body().Raw("v", "1").Add("ajustes", p.text).Raw("fondos", list + "]").End()); if (box.empty()) return {"servidor"}; if (box.size() > kCopy) return {"grande"};
    Json j; auto f = Again(cancel, [&]() -> Fault { if (CloudUser() != user) return {"sesion"}; return Ask(L"PUT", L"/v1/nube/copia/" + std::to_wstring(s.version), box, j, true, cancel, 30, L"application/octet-stream"); });
    if (f.code == "version" && j["version"].whole(0, 1 << 30) == s.version + 1) { std::string now; if (!Fetch_(user, L"/v1/nube/copia/" + std::to_wstring(s.version + 1), now, kCopy, cancel) && now == box) f = {}; else return {"version"}; }      // puede ser la nuestra, si se perdió la respuesta
    else if (!f && j["version"].whole(0, 1 << 30) != s.version + 1) return {"servidor"}; if (f) return f; m.joined = m.seen = ++s.version; Store(user, m); return {};
}

// ---------- Guardar ----------
Fault VaultSave(const std::string& text, const std::vector<VaultFile>& files, bool sure, VaultDone& done, ProgressFn fn, void* ctx, HANDLE cancel) {
    done = {}; Turn turn(cancel); if (!turn.in) return {"cancelado"}; std::wstring user; Memory m; State s; if (auto f = Begin(user, m, s, cancel)) return f; done.version = s.version; if (s.version > m.joined) return {"version"}; auto u = Utf8(user);
    Paper was; if (s.version) if (auto f = ReadPaper(user, m, s.version, was, cancel)) return f; auto names = Mac(m.key, "lw-nube1 nombres"), lock = Mac(m.key, "lw-nube1 archivos");
    std::vector<Item> all; std::set<std::string> now; ULONGLONG huge = 0; for (auto& f : files) { Item i; if (!OpenItem(f, names, s.most, i, cancel)) return Halted(cancel) ? Fault{"cancelado"} : Fault{"archivo", Utf8(f.id).substr(0, 60)}; if (i.key.empty()) { if (i.size) { done.left++; huge += Boxed(i.size); } continue; } if (now.insert(i.key).second) all.push_back(std::move(i)); }
    // Lo de la nube que no está aquí: si este PC lo tuvo, es que se ha quitado; si no, es de otro PC y se respeta.
    Paper paper; paper.text = text; std::vector<Entry> kept; int gone = 0; for (auto& e : was.files) if (!now.count(e.key)) { if (m.had.count(e.key)) gone++; else kept.push_back(e); } if (!sure && gone > 1 && size_t(gone) * 2 > was.files.size()) return {"nube_menos"};      // una biblioteca que de pronto está casi vacía suele ser un accidente
    auto up = [&](const Item& i) { auto k = s.files.find(i.key); return k != s.files.end() && k->second.second && k->second.first == Boxed(i.size); }; ULONGLONG sum = 0, want = huge; size_t count = kept.size(); for (auto& e : kept) sum += Boxed(e.size); for (auto& i : all) if (up(i)) { sum += Boxed(i.size); count++; }
    want += sum; std::vector<Item*> add; for (auto& i : all) if (!up(i)) { auto b = Boxed(i.size); want += b; if (sum + b <= s.most && count < s.many) { sum += b; count++; add.push_back(&i); } else done.left++; } if (done.left && want > s.most) done.missing = want - s.most;
    auto list = [&](const std::set<std::string>& sent) { paper.files = kept; for (auto& i : all) if (up(i) || sent.count(i.key)) paper.files.push_back({i.key, Utf8(i.from->id), i.size}); return !s.version || paper.text != was.text || paper.files != was.files; }; for (auto& i : all) m.had.insert(i.key);
    auto put = [&](const std::set<std::string>& sent) -> Fault { if (!list(sent)) return {}; if (auto f = WritePaper(user, m, s, paper, cancel)) return f; was = paper; return {}; };
    // Primero los ajustes, que son lo importante y no pesan. Solo cuando ya no los nombra nadie se borran los fondos que sobran, y así dejan sitio a los nuevos.
    if (auto f = put({})) return f; done.saved = true; done.version = s.version; { std::set<std::string> still = now; for (auto& e : kept) still.insert(e.key); for (auto& [k, v] : s.files) if (!still.count(k)) { Json j; Ask(L"DELETE", FilePath(k), "", j, true); } }
    for (auto k = m.had.begin(); k != m.had.end();) if (now.count(*k)) ++k; else k = m.had.erase(k); Store(user, m);

    struct Piece { const Item* i; ULONGLONG n; }; std::vector<Piece> parts; std::set<std::string> sent, out; SRWLOCK guard = SRWLOCK_INIT; Fault full; Meter meter{fn, ctx, 0};
    auto f = Crew((int)add.size(), [&](int k) -> Fault {
        auto& i = *add[k]; Json j; auto f = Again(cancel, [&]() -> Fault { if (CloudUser() != user) return {"sesion"}; return Ask(L"PUT", FilePath(i.key), Body().Raw("bytes", std::to_string(Boxed(i.size))).End(), j, true, cancel); }); AcquireSRWLockExclusive(&guard);
        if (f.code == "limite_nube" || f.code == "sin_espacio" || f.code == "demasiados") { full = f; out.insert(i.key); f = {}; }      // los demás y los ajustes se guardan igual
        else if (!f) for (auto& n : j["faltan"].list) if (auto at = (ULONGLONG)n.whole(0, 1 << 20); n.kind == Json::NUMBER && at < PiecesOf(i.size)) { parts.push_back({&i, at}); meter.total += (LONG64)std::min<ULONGLONG>(kPiece, i.size - at * kPiece); } ReleaseSRWLockExclusive(&guard); return f;
    });
    if (!f) f = Crew((int)parts.size(), [&](int k) -> Fault {
        auto& p = parts[k]; auto at = p.n * kPiece; auto size = (DWORD)std::min<ULONGLONG>(kPiece, p.i->size - at); std::string plain(size, 0); if (Halted(cancel)) return {"cancelado"}; if (!ReadAt(p.i->h, at, plain.data(), size)) return {"archivo"}; auto box = Lock_(lock, FileAbout(u, p.i->key, p.n, PiecesOf(p.i->size)), plain); if (box.empty()) return {"servidor"};
        auto f = Again(cancel, [&]() -> Fault { if (CloudUser() != user) return {"sesion"}; Json j; return Ask(L"PUT", FilePath(p.i->key) + L"/" + std::to_wstring(p.n), box, j, true, cancel, 120, L"application/octet-stream"); }); if (!f) meter.Add(size); return f;
    });
    if (f) return Halted(cancel) ? Fault{"cancelado"} : f; for (auto i : add) if (!out.count(i->key)) sent.insert(i->key); else { done.left++; if (full.code == "limite_nube") done.missing += Boxed(i->size); } done.sent = (int)sent.size(); if (!sent.empty()) if (auto g = put(sent)) return g; done.version = s.version; if (fn) fn(100, ctx);
    return full ? full : done.left ? Fault{"limite_nube"} : Fault{};
}

// ---------- Recuperar ----------
static std::wstring TailOf(const std::wstring& id) { auto d = id.find_last_of(L'.'); if (d == id.npos || id.size() - d > 6 || id.size() - d < 2) return L".bin"; auto t = id.substr(d); for (auto& c : t) c = c >= L'A' && c <= L'Z' ? wchar_t(c + 32) : c; return t.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789", 1) == t.npos ? t : L".bin"; }
void VaultDrop(VaultLoot& loot) { if (!loot.dir.empty()) DropTemp(loot.dir); loot = {}; }
Fault VaultLoad(const std::vector<VaultFile>& mine, VaultLoot& loot, ProgressFn fn, void* ctx, HANDLE cancel) {
    loot = {}; Turn turn(cancel); if (!turn.in) return {"cancelado"}; std::wstring user; Memory m; State s; if (auto f = Begin(user, m, s, cancel)) return f; if (!s.version) return {}; auto u = Utf8(user); Paper p; if (auto f = ReadPaper(user, m, s.version, p, cancel)) return f; if (s.version > m.seen) { m.seen = s.version; Store(user, m); }
    auto names = Mac(m.key, "lw-nube1 nombres"), lock = Mac(m.key, "lw-nube1 archivos"); std::map<std::string, std::wstring> here; std::set<ULONGLONG> sizes; for (auto& e : p.files) sizes.insert(e.size);
    for (auto& f : mine) { WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesExW(f.file.c_str(), GetFileExInfoStandard, &a) || !sizes.count(ULONGLONG(a.nFileSizeHigh) << 32 | a.nFileSizeLow)) continue; Item i; if (OpenItem(f, names, ~0ull >> 1, i, cancel) && !i.key.empty()) here[i.key] = f.id; if (Halted(cancel)) return {"cancelado"}; }      // solo se leen los que pesan igual que alguno
    struct Get { size_t to; ULONGLONG n; }; std::vector<Get> parts; std::vector<HANDLE> hands; Meter meter{fn, ctx, 0}; auto shut = [&] { for (auto h : hands) if (h != INVALID_HANDLE_VALUE) CloseHandle(h); hands.clear(); }; auto stop = [&](Fault f) { shut(); VaultDrop(loot); return Halted(cancel) ? Fault{"cancelado"} : f; };
    for (auto& e : p.files) {
        VaultFile v; v.id = Tidy(Wide(e.id), 200); v.key = e.key; v.size = e.size; if (auto k = here.find(e.key); k != here.end()) { v.id = k->second; v.here = true; loot.files.push_back(v); hands.push_back(INVALID_HANDLE_VALUE); continue; } auto k = s.files.find(e.key); if (k == s.files.end() || !k->second.second || k->second.first != Boxed(e.size)) { loot.lost++; continue; }
        if (loot.dir.empty() && (loot.dir = NewTemp()).empty()) return stop({"disco"}); v.file = loot.dir + std::to_wstring(loot.files.size() + 1) + TailOf(v.id); HANDLE h = CreateFileW(v.file.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr); hands.push_back(h); LARGE_INTEGER z; z.QuadPart = (LONGLONG)e.size; if (h == INVALID_HANDLE_VALUE || !SetFilePointerEx(h, z, nullptr, FILE_BEGIN) || !SetEndOfFile(h)) return stop({"disco"});      // el sitio se aparta antes de bajar nada
        for (ULONGLONG n = 0; n < PiecesOf(e.size); n++) parts.push_back({loot.files.size(), n}); meter.total += (LONG64)e.size; loot.files.push_back(v);
    }
    auto f = Crew((int)parts.size(), [&](int k) -> Fault {
        auto& g = parts[k]; auto& v = loot.files[g.to]; if (Halted(cancel)) return {"cancelado"}; std::string box; if (auto f = Fetch_(user, FilePath(v.key) + L"/" + std::to_wstring(g.n), box, 1 << 20, cancel)) return f; auto plain = Unlock_(lock, FileAbout(u, v.key, g.n, PiecesOf(v.size)), box);
        auto at = g.n * kPiece; if (plain.size() != std::min<ULONGLONG>(kPiece, v.size - at)) return {"nube_rota"}; if (!WriteAt(hands[g.to], at, plain.data(), (DWORD)plain.size())) return {"disco"}; meter.Add(plain.size()); return {};
    });
    if (f) return stop(f); for (size_t k = 0; k < hands.size(); k++) if (hands[k] != INVALID_HANDLE_VALUE && NameOf(names, hands[k], loot.files[k].size, cancel) != loot.files[k].key) return stop({"nube_rota"});      // entero y el mismo que se guardó
    shut(); loot.version = s.version; loot.text = p.text; if (fn) fn(100, ctx); return {};
}
Fault VaultKept(const VaultLoot& loot, const std::vector<std::string>& got) { Turn turn; auto user = CloudUser(); if (!GoodUser(user)) return {"sesion"}; Memory m; Recall(user, m); if (m.key.empty()) return {"nube_llave"}; m.joined = std::max(m.joined, loot.version); m.seen = std::max(m.seen, loot.version); for (auto& k : got) if (OnlyHex(k, 32)) m.had.insert(k); Store(user, m); return {}; }

int VaultTrial() {
    int bad = 0; auto is = [&](const std::string& got, const char* want) { bad += got != want; }; std::string vault(32, 7); const wchar_t* code = L"abcde-23456-fghjk-789lm-npqrs-tuvwx"; is(VaultProof(L"maria", code), "49940253b7c0dce957ae800b80f256cabbc28108310874c8adf3f90d40f830fa"); is(HexOf(CodeKey(code, "maria")), "ce5a6b6f99be730dfd6aaa159fe2ac8bb38292966314cc65389a6391d1d704c8"); is(HexOf(PassKey(L"contraseña", "000102030405060708090a0b0c0d0e0f")), "70dfe4fad2fc786eff64cb9757e5ec05955335760c4e4bdc139524a68c17bd4c");
    auto key = Mac(vault, "lw-nube1 copia"); auto box = LockWith(std::string(12, 1), key, PaperAbout("maria", 1), "hola"); is(HexOf(box), "01010101010101010101010132efa0c1cf319ef5466e064568ac7f1d6beb7288"); is(Unlock_(key, PaperAbout("maria", 1), box), "hola"); is(Unlock_(key, PaperAbout("maria", 2), box), ""); box[14] ^= 1; is(Unlock_(key, PaperAbout("maria", 1), box), ""); return bad;
}

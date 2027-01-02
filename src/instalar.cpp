// El programa se instala solo: el mismo .exe se copia a la carpeta de programas del usuario, sin permisos de administrador y sin descargar nada.
#include "common.h"
#include <aclapi.h>
#include <shellapi.h>
#include <shlobj_core.h>
#include <tlhelp32.h>
#include <algorithm>

static const wchar_t kExe[] = L"LightWallpapers.exe", kOld[] = L"LightWallpapers.anterior.exe";
// En pruebas todo se llama de otra manera: una prueba nunca puede tocar la instalación de verdad.
static std::wstring Name() { return Trial() ? APP_NAME L" Prueba" : APP_NAME; }
static std::wstring Key() { return std::wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\LightWallpapers") + (Trial() ? L"Prueba" : L""); }
static std::wstring Folder(REFKNOWNFOLDERID id) { PWSTR p = nullptr; std::wstring r; if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &p)) && p && *p) r = std::wstring(p) + L"\\"; CoTaskMemFree(p); return r; }
static bool Same(const std::wstring& a, const std::wstring& b) { return !a.empty() && !_wcsicmp(a.c_str(), b.c_str()); }

std::wstring InstallDir() {
    static std::wstring s = [] { auto d = Folder(FOLDERID_UserProgramFiles); if (d.empty()) { d = Folder(FOLDERID_LocalAppData); if (!d.empty()) d += L"Programs\\"; } return d.empty() ? d : d + Name() + L"\\"; }();
    return s;      // vacío si Windows no sabe decirlo; entonces ni se instala ni se borra nada
}
bool Installed() { return Same(InstallDir(), BaseDir()); }
bool CanInstall() { return !InstallDir().empty() && !Installed() && DataDir() != BaseDir() && (!Trial() || GetEnvironmentVariableW(L"FONDO_INSTALAR", nullptr, 0) > 0); }
// La carpeta de datos es la propia del programa, y no otra a la que se haya llegado por error.
static bool OwnData() { auto l = Folder(FOLDERID_LocalAppData); return Same(DataDir(), InstallDir()) || (!l.empty() && Same(DataDir(), l + Name() + L"\\")); }
static bool Safe() { return Installed() && (!Trial() || OwnData()); }

static void Shut(const wchar_t* cls) {
    HWND w = FindWindowW(cls, nullptr); DWORD pid = 0; if (!w) return; GetWindowThreadProcessId(w, &pid); if (pid == GetCurrentProcessId()) return;
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid); PostMessageW(w, WM_CLOSE, 0, 0); if (h) { WaitForSingleObject(h, 8000); CloseHandle(h); }
}

// Los que trabajan sin ventana, como el que optimiza vídeos durante minutos, no se enteran de lo anterior: seguirían escribiendo en lo que se está borrando.
static void StopRest() {
    HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e{sizeof e}; if (all == INVALID_HANDLE_VALUE) return;
    DWORD asks = 0; if (HWND w = FindWindowW(CREATOR_CLASS, nullptr)) GetWindowThreadProcessId(w, &asks);      // si el editor sigue abierto es que pregunta si guarda lo que hay a medias: ese no se corta
    for (BOOL on = Process32FirstW(all, &e); on; on = Process32NextW(all, &e)) {
        if (e.th32ProcessID == GetCurrentProcessId() || e.th32ProcessID == asks || (_wcsicmp(e.szExeFile, kExe) && _wcsicmp(e.szExeFile, kOld))) continue; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, e.th32ProcessID); if (!h) continue;
        wchar_t f[2048]; DWORD n = 2048; if (QueryFullProcessImageNameW(h, 0, f, &n) && (Same(f, InstallDir() + kExe) || Same(f, InstallDir() + kOld)) && TerminateProcess(h, 0)) WaitForSingleObject(h, 3000); CloseHandle(h);      // solo los de esta instalación, no los de una copia portátil
    }
    CloseHandle(all);
}

static std::wstring LinkIn(REFKNOWNFOLDERID id) { auto d = Folder(id); return d.empty() ? d : d + Name() + L".lnk"; }
static bool PutLink(const std::wstring& link, const std::wstring& exe, const std::wstring& dir) {
    Com<IShellLinkW> l; Com<IPersistFile> f; if (link.empty() || FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(l.put())))) return false;
    l->SetWorkingDirectory(dir.c_str()); l->SetDescription(Name().c_str());
    return SUCCEEDED(l->SetPath(exe.c_str())) && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(f.put()))) && SUCCEEDED(f->Save(link.c_str(), TRUE));
}
// Solo si lleva a esta instalación: con el mismo nombre puede haber uno de una copia portátil. El Explorador puede tenerlo cogido un instante.
static void DropLink(const std::wstring& link) {
    for (int k = 0; k < 15 && !link.empty() && Exists(link); k++) {
        Com<IShellLinkW> l; Com<IPersistFile> f; wchar_t to[MAX_PATH] = L""; if (k) Sleep(200); if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(l.put()))) || FAILED(l->QueryInterface(IID_PPV_ARGS(f.put())))) return;
        if (FAILED(f->Load(link.c_str(), STGM_READ))) continue; if (FAILED(l->GetPath(to, MAX_PATH, nullptr, 0)) || !Same(to, InstallDir() + kExe)) return; DeleteFileW(link.c_str());
    }
}

// La ficha que lee Windows en Ajustes > Aplicaciones.
static bool Register(const std::wstring& exe, const std::wstring& dir) {
    HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, Key().c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr)) return false; bool ok = true;
    auto text = [&](const wchar_t* n, const std::wstring& v) { ok &= !RegSetValueExW(k, n, 0, REG_SZ, (const BYTE*)v.c_str(), DWORD((v.size() + 1) * 2)); };
    auto num = [&](const wchar_t* n, DWORD v) { ok &= !RegSetValueExW(k, n, 0, REG_DWORD, (const BYTE*)&v, sizeof v); };
    WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW(exe.c_str(), GetFileExInfoStandard, &a); auto q = L"\"" + exe + L"\" --desinstalar";
    text(L"DisplayName", Name()); text(L"DisplayVersion", APP_VERSION); text(L"Publisher", L"calviciemaster52"); text(L"DisplayIcon", exe); text(L"InstallLocation", dir); text(L"UninstallString", q); text(L"QuietUninstallString", q + L" callado");
    text(L"URLInfoAbout", L"https://github.com/calviciemaster52/Light-Wallpapers"); num(L"NoModify", 1); num(L"NoRepair", 1); num(L"EstimatedSize", a.nFileSizeLow / 1024); RegCloseKey(k); return ok;
}

void NoteVersion() { if (Safe()) Register(InstallDir() + kExe, InstallDir()); }      // tras actualizarse, Windows enseña la versión nueva

static HANDLE Start(const std::wstring& exe, const std::wstring& args, const std::wstring& dir) {
    auto cmd = L"\"" + exe + L"\" " + args; STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) return nullptr;
    CloseHandle(pi.hThread); return pi.hProcess;
}

// ---------- Lo que guardó otra copia ----------
// Quien usaba el programa sin instalar tiene sus fondos y ajustes al lado del .exe, y la copia instalada mira en su propia carpeta: parecería que
// se ha perdido todo. Aquí se encuentra la copia de antes; traerla es cosa de copia.h. Solo se mira donde escribe este usuario: su registro, sus
// accesos directos y lo que tiene abierto.
static std::vector<std::wstring> Split(const std::wstring& t) { std::vector<std::wstring> v; for (size_t i = 0; i < t.size();) { auto e = std::min(t.find(L'|', i), t.size()); if (e > i) v.push_back(t.substr(i, e - i)); i = e + 1; } return v; }
// El archivo es de este usuario o de los administradores. En un USB sin permisos no hay dueño que valga, y está en su mano.
static bool Owned(const std::wstring& f) {
    DWORD flags = 0; if (GetVolumeInformationW(f.substr(0, 3).c_str(), nullptr, 0, nullptr, nullptr, &flags, nullptr, 0) && !(flags & FILE_PERSISTENT_ACLS)) return true;
    PSID who = nullptr; PSECURITY_DESCRIPTOR sd = nullptr; if (GetNamedSecurityInfoW(f.c_str(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &who, nullptr, nullptr, nullptr, &sd)) return false;
    bool ok = who && IsWellKnownSid(who, WinBuiltinAdministratorsSid); HANDLE t; if (!ok && who && OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) { BYTE b[256]; DWORD n = 0; ok = GetTokenInformation(t, TokenUser, b, sizeof b, &n) && EqualSid(((TOKEN_USER*)b)->User.Sid, who); CloseHandle(t); } LocalFree(sd); return ok;
}
static bool Ours_(const std::wstring& exe) { auto n = exe.substr(exe.find_last_of(L'\\') + 1); return n.size() > 18 && !_wcsnicmp(n.c_str(), L"LightWallpapers", 15) && !_wcsicmp(n.c_str() + n.size() - 4, L".exe"); }
// Tiene fondos que en esta biblioteca no están. Nunca se toca la red: un acceso directo viejo a otro PC dejaría esto esperando.
static bool Holds(const std::wstring& d) {
    if (d.size() < 4 || d[1] != L':' || Same(d, DataDir())) return false; auto kind = GetDriveTypeW(d.substr(0, 3).c_str()); if (kind != DRIVE_FIXED && kind != DRIVE_REMOVABLE) return false;
    auto at = GetFileAttributesW((d + L"fondos").c_str()); if (at == INVALID_FILE_ATTRIBUTES || !(at & FILE_ATTRIBUTE_DIRECTORY) || (at & FILE_ATTRIBUTE_REPARSE_POINT) || !Exists(d + L"config.ini") || !Owned(d + L"config.ini")) return false;
    WIN32_FIND_DATAW f; HANDLE k = FindFirstFileW((d + L"fondos\\*").c_str(), &f); if (k == INVALID_HANDLE_VALUE) return false; bool some = false;
    do { WIN32_FILE_ATTRIBUTE_DATA a{}; if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || f.cFileName[0] == L'_') continue; some = !GetFileAttributesExW((LibraryDir() + f.cFileName).c_str(), GetFileExInfoStandard, &a) || a.nFileSizeLow != f.nFileSizeLow; } while (!some && FindNextFileW(k, &f)); FindClose(k); if (some) return true;
    wchar_t v[300]; GetPrivateProfileStringW(L"fondo", L"actual", L"", v, 300, (d + L"config.ini").c_str()); auto now = CfgGet(L"actual", L""); return *v && _wcsicmp(v, L"original") && (now.empty() || now == L"original" || now == L"escena:ondas");      // sin fondos propios pero con sus ajustes, y aquí está todo por estrenar
}
static void LinksIn(const std::wstring& dir, std::vector<std::wstring>& exes, int deep) {
    WIN32_FIND_DATAW f; HANDLE k = dir.empty() ? INVALID_HANDLE_VALUE : FindFirstFileW((dir + L"*").c_str(), &f); if (k == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = f.cFileName; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (deep && n[0] != L'.' && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) LinksIn(dir + n + L"\\", exes, deep - 1); continue; }
        if (n.size() < 5 || _wcsicmp(n.c_str() + n.size() - 4, L".lnk")) continue; Com<IShellLinkW> l; Com<IPersistFile> p; wchar_t to[MAX_PATH] = L"";
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(l.put()))) && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(p.put()))) && SUCCEEDED(p->Load((dir + n).c_str(), STGM_READ)) && SUCCEEDED(l->GetPath(to, MAX_PATH, nullptr, SLGP_RAWPATH))) exes.push_back(to);
    } while (FindNextFileW(k, &f)); FindClose(k);
}
static std::wstring ExeOf(HWND w) { DWORD pid = 0; GetWindowThreadProcessId(w, &pid); HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); wchar_t f[2048] = L""; DWORD n = 2048; if (h) { if (!QueryFullProcessImageNameW(h, 0, f, &n)) f[0] = 0; CloseHandle(h); } return f; }
static std::vector<std::wstring> Traces() {      // carpetas donde ha estado el programa, sin mirar aún qué hay en ellas
    std::vector<std::wstring> exes = {ExePath()}, dirs = Split(CfgGet(L"rastro", L"")); for (auto c : {HOST_CLASS, PANEL_CLASS}) if (HWND w = FindWindowW(c, nullptr)) exes.push_back(ExeOf(w));
    if (Trial()) { wchar_t t[2048]; if (DWORD n = GetEnvironmentVariableW(L"FONDO_OTRAS", t, 2048); n && n < 2048) for (auto& d : Split(t)) dirs.push_back(d); }      // las pruebas dicen dónde: nunca encuentran lo de verdad
    else {
        for (auto& e : LinkedExes()) exes.push_back(e); LinksIn(Folder(FOLDERID_Desktop), exes, 0); LinksIn(Folder(FOLDERID_Programs), exes, 2); auto roam = Folder(FOLDERID_RoamingAppData); if (!roam.empty()) LinksIn(roam + L"Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar\\", exes, 0);
        for (auto r : {L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\Shell\\MuiCache", L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Compatibility Assistant\\Store"}) {      // los programas que Windows recuerda haber abierto, aunque ya no haya ningún acceso
            HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, r, 0, KEY_READ, &k)) continue; std::vector<wchar_t> n(16384); for (DWORD i = 0;; i++) { DWORD z = (DWORD)n.size(); auto e = RegEnumValueW(k, i, n.data(), &z, nullptr, nullptr, nullptr, nullptr); if (e == ERROR_MORE_DATA) continue; if (e) break; std::wstring s(n.data(), z); if (s.size() > 16 && !_wcsicmp(s.c_str() + s.size() - 16, L".FriendlyAppName")) s.resize(s.size() - 16); exes.push_back(s); } RegCloseKey(k);
        }
    }
    for (auto& e : exes) if (Ours_(e)) dirs.push_back(e.substr(0, e.find_last_of(L'\\') + 1));
    std::vector<std::wstring> v; for (auto& d : dirs) { if (!d.empty() && d.back() != L'\\') d += L'\\'; if (std::none_of(v.begin(), v.end(), [&](auto& x) { return Same(x, d); })) v.push_back(d); } return v;
}
// La copia que se usaba hasta que se instaló esta. Lo apunta Install; en lo instalado antes de que existiera esto, es la que se cerró justo entonces,
// y ahí solo se añade lo que falte: quizá lleve días eligiendo aquí sus ajustes.
static std::wstring InUse_() {      // la que está en marcha o, si no hay ninguna y aquí está todo por estrenar, la que se abre al encender. Un acceso viejo no dice que se use
    auto dir = [](const std::wstring& e) { return e.substr(0, e.find_last_of(L'\\') + 1); }; if (HWND w = FindWindowW(HOST_CLASS, nullptr)) return dir(ExeOf(w)); if (Trial()) return L"";
    WIN32_FIND_DATAW f; if (HANDLE k = FindFirstFileW((LibraryDir() + L"*").c_str(), &f); k != INVALID_HANDLE_VALUE) { bool own = false; do own = !(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'_'; while (!own && FindNextFileW(k, &f)); FindClose(k); if (own) return L""; }
    auto v = LinkedExes(); return dir(v[0].empty() ? v[1] : v[0]);
}
int OldRules(const std::wstring& d) {
    if (!CfgGet(L"atendidas", L"").empty()) return 0; if (auto m = CfgGet(L"manda", L""); !m.empty()) return Same(m, d) ? 2 : 0; auto in = InstallDir(); if (in.empty()) return 0;
    WIN32_FILE_ATTRIBUTE_DATA a{}, b{}; if (!GetFileAttributesExW(in.substr(0, in.size() - 1).c_str(), GetFileExInfoStandard, &a) || !GetFileAttributesExW((d + L"config.ini").c_str(), GetFileExInfoStandard, &b)) return 0;
    auto at = [](FILETIME t) { return LONGLONG(ULONGLONG(t.dwHighDateTime) << 32 | t.dwLowDateTime); }; auto gap = at(a.ftCreationTime) - at(b.ftLastWriteTime); return std::max(gap, -gap) < 600 * 10000000ll;
}
std::vector<std::wstring> OldData() {      // la usada más tarde, primero. Una copia portátil se basta sola: no busca nada en el PC donde se abre
    std::vector<std::pair<ULONGLONG, std::wstring>> v; if (Same(DataDir(), BaseDir()) && !Installed()) return {}; auto done = Split(CfgGet(L"atendidas", L""));
    for (auto& d : Traces()) { if (std::any_of(done.begin(), done.end(), [&](auto& x) { return Same(x, d); }) || !Holds(d)) continue; WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW((d + L"config.ini").c_str(), GetFileExInfoStandard, &a); v.push_back({ULONGLONG(a.ftLastWriteTime.dwHighDateTime) << 32 | a.ftLastWriteTime.dwLowDateTime, d}); }
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; }); std::stable_partition(v.begin(), v.end(), [](auto& x) { return OldRules(x.second) != 0; }); std::vector<std::wstring> r; for (auto& [t, d] : v) r.push_back(d); return r;
}
void OldDone(const std::wstring& dir) { CfgSet(L"atendidas", CfgGet(L"atendidas", L"") + dir + L"|"); }

// El vigilante que esté en marcha se cierra al final, con todo ya en su sitio: si algo falla, el fondo ni se entera.
bool Install(bool desktopIcon, bool startWithPc, bool rightClick) {
    auto dir = InstallDir(), exe = dir + kExe, old = dir + kOld; if (dir.empty() || Installed()) return false;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); SHCreateDirectoryExW(nullptr, dir.substr(0, dir.size() - 1).c_str(), nullptr);
    bool had = Exists(exe), ok = PutProgram(ExePath(), exe, old); DWORD why = GetLastError();
    if (!ok) {
        bool on = false; if (had && (why == ERROR_ACCESS_DENIED || why == ERROR_SHARING_VIOLATION)) { on = FindWindowW(HOST_CLASS, nullptr) != nullptr; Shut(HOST_CLASS); ok = PutProgram(ExePath(), exe, old); why = GetLastError(); }      // el apartado de otra vez sigue en marcha
        if (!ok) { Log(L"Instalar: no se pudo copiar el programa, error %lu", why); if (on) if (HANDLE h = Launch(L"--silencio")) CloseHandle(h); if (!had) RemoveDirectoryW(dir.c_str()); return false; }
    }
    { std::wstring t; for (auto& d : Traces()) if (Holds(d)) t += d + L"|"; if (!t.empty()) { CfgSet(L"rastro", t); if (auto d = InUse_(); Holds(d)) CfgSet(L"manda", d); } }      // antes de que el arranque y el clic derecho pasen a ser de la copia nueva: luego ya no dirían dónde estaba la otra
    auto link = LinkIn(FOLDERID_Programs); const wchar_t* step = L"";
    if (ok) { step = L"crear el acceso directo"; ok = PutLink(link, exe, dir); why = GetLastError(); }
    if (ok) { step = L"apuntarlo en Windows"; ok = Register(exe, dir); why = GetLastError(); }
    if (ok) {
        step = L"abrir la copia instalada"; DWORD code = 1; HANDLE h = Start(exe, std::wstring(L"--instalado ") + (startWithPc ? L"1" : L"0") + (rightClick ? L"1" : L"0"), dir); why = GetLastError();
        if (h) { if (WaitForSingleObject(h, 15000) == WAIT_TIMEOUT) code = 0; else GetExitCodeProcess(h, &code); CloseHandle(h); } ok = !code;      // si solo va lenta, ya terminará
    }
    if (!ok) {
        Log(L"Instalar: no se pudo %s, error %lu", step, why); if (!had) { DropLink(link); RegDeleteKeyW(HKEY_CURRENT_USER, Key().c_str()); }
        DeleteFileW(exe.c_str()); if (had) MoveFileExW(old.c_str(), exe.c_str(), 0); else RemoveDirectoryW(dir.c_str()); return false;
    }
    if (desktopIcon && !PutLink(LinkIn(FOLDERID_Desktop), exe, dir)) Log(L"Instalar: no se pudo crear el acceso directo del escritorio");
    Shut(HOST_CLASS); DeleteFileW(old.c_str()); return true;
}

int RunInstalled(const std::wstring& flags) {
    if (flags.size() < 2 || !Safe()) return 1; SetAutostart(flags[0] == L'1');
    SetContextMenu(flags[1] == L'1');
    if (auto was = CfgGet(L"volver", L""); !was.empty()) {      // se desinstaló sin borrar los fondos: al volver a instalarla, sigue el que estaba puesto
        auto all = Library(); bool have = std::any_of(all.begin(), all.end(), [&](auto& i) { return !_wcsicmp(i.id.c_str(), was.c_str()); }); if (have && CfgGet(L"actual", L"") == L"original") { CfgSet(L"actual", was); CfgSet(L"pantallas", CfgGet(L"volver_pantallas", L"0")); if (HANDLE h = Launch(L"--aplicar callado")) CloseHandle(h); } CfgSet(L"volver", L""); CfgSet(L"volver_pantallas", L"");
    }
    return 0;
}

// Quita solo los archivos del programa. Uno en marcha, como este mismo, no se puede borrar pero sí apartar: acaba en la carpeta temporal del mismo disco, que limpia Windows.
// Dejarlo para el próximo arranque (MOVEFILE_DELAY_UNTIL_REBOOT) pediría permisos de administrador, y borrarlo desde otro proceso exigiría dejar allí otra copia igual.
static bool Erase(const std::wstring& dir) {
    auto away = Folder(FOLDERID_LocalAppData) + L"Temp\\"; SetCurrentDirectoryW(away.c_str()); bool gone = true;      // la carpeta de trabajo de un programa no se puede quitar
    DeleteFileW((dir + kExe + L".nuevo").c_str()); for (auto n : {kOld, kExe}) {
        auto f = dir + n, to = away + L"LightWallpapers-quitado-" + std::to_wstring(GetCurrentProcessId()) + (n == kOld ? L"b.exe" : L".exe");
        for (int k = 0; k < 15 && Exists(f) && !DeleteFileW(f.c_str()) && !MoveFileExW(f.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING); k++) Sleep(200);      // un antivirus puede tenerlo un instante
        gone &= !Exists(f);
    }
    for (int k = 0; k < 25 && !RemoveDirectoryW(dir.c_str()) && GetLastError() == ERROR_SHARING_VIOLATION; k++) Sleep(200);      // un proceso auxiliar que aún se está cerrando. Si el usuario guardó algo ahí, se queda
    return gone;
}
// A la papelera, y solo lo que el programa crea. Windows avisa si algo no cabe en ella.
static bool DropData() {
    if (!OwnData()) return false; auto d = DataDir(); std::wstring from; DeleteFileW((d + L"cuenta.dat").c_str()); DeleteFileW((d + L"cuenta.dat.nuevo").c_str());      // la sesión de la galería, del todo: no pinta nada en la papelera
    for (auto n : {L"config.ini", L"config.antes.ini", L"registro.txt", L"recuperado.crea", L"bloqueo.jpg", L"pegado.png", L"config.ini.nuevo", L"fondos", L"galeria", L"temporal", L"herramientas", L"compartir"}) if (Exists(d + n)) { from += d + n; from += L'\0'; }
    if (!from.empty()) { SHFILEOPSTRUCTW op{}; op.wFunc = FO_DELETE; op.pFrom = from.c_str(); op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING; if (SHFileOperationW(&op) || op.fAnyOperationsAborted) return false; }
    if (!Same(d, InstallDir())) RemoveDirectoryW(d.c_str());
    return true;
}

// Si el archivo del fondo de siempre ya no existe, la única copia es la nuestra: antes de borrar la biblioteca se deja en Imágenes, y Windows la usa desde ahí.
static void KeepOriginal() {
    auto lib = LibraryDir(), to = Folder(FOLDERID_Pictures); std::map<std::wstring, std::wstring> done; if (to.empty()) return;
    for (auto& m : Monitors()) {
        auto p = OriginalFor(m.key); if (_wcsnicmp(p.c_str(), lib.c_str(), lib.size()) || !Exists(p)) continue; auto& n = done[p];
        if (n.empty()) { auto dot = p.find_last_of(L'.'); auto ext = dot == p.npos || dot < lib.size() ? L"" : p.substr(dot); for (int k = 1; k < 100; k++) { auto f = to + Tr(L"Tu fondo de siempre", L"Your usual wallpaper") + (k > 1 ? L" (" + std::to_wstring(k) + L")" : L"") + ext; if (CopyFileW(p.c_str(), f.c_str(), TRUE)) { n = f; break; } if (GetLastError() != ERROR_FILE_EXISTS) break; } }
        if (!n.empty()) CfgSet((L"original_" + m.key).c_str(), n); else Log(L"Desinstalar: no se pudo guardar tu fondo de siempre en Imágenes, error %lu", GetLastError());
    }
}

int RunUninstall(bool quiet) {
    if (!Safe()) return 1; bool wipe = false; auto title = Name();
    if (!quiet) {
        if (MessageBoxW(nullptr, Tr(L"Se quitará Light Wallpapers de este PC y volverá tu fondo de siempre.", L"Light Wallpapers will be removed from this PC and your usual wallpaper comes back."), title.c_str(), MB_OKCANCEL | MB_ICONQUESTION | MB_SETFOREGROUND) != IDOK) return 2;
        wipe = MessageBoxW(nullptr, Tr(L"¿Borrar también los fondos que has añadido y tus ajustes?\nIrán a la papelera. Si eliges «No», se quedan por si vuelves.", L"Also delete the wallpapers you added and your settings?\nThey go to the recycle bin. Choose \"No\" to keep them in case you come back."), title.c_str(), MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION | MB_SETFOREGROUND) == IDYES;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); for (auto c : {HOST_CLASS, PANEL_CLASS, CREATOR_CLASS}) Shut(c); StopRest();
    if (auto was = CfgGet(L"actual", L""); !was.empty()) { if (was != L"original" && !wipe) { CfgSet(L"volver", was); CfgSet(L"volver_pantallas", std::to_wstring(Layout())); } CfgSet(L"actual", L"original"); CfgSet(L"pantallas", L"0"); if (wipe) KeepOriginal(); RunApply(true); }      // vacío: nunca llegó a poner un fondo, y no se sabe cuál había
    if (!CfgGet(L"inicio", L"").empty() || StartsHere()) SetAutostart(false);      // lo que sea de una copia portátil no se toca
    if (Same(ContextExe(), ExePath())) SetContextMenu(false);
    SetSaver(false); DropLink(LinkIn(FOLDERID_Programs)); DropLink(LinkIn(FOLDERID_Desktop));
    auto sorry = [&](const std::wstring& what) { if (!quiet) MessageBoxW(nullptr, what.c_str(), title.c_str(), MB_OK | MB_ICONWARNING | MB_SETFOREGROUND); };
    if (wipe && !DropData()) sorry(Tr(L"No se han podido borrar todos tus fondos y ajustes: otro programa tiene abierto alguno, o no has querido seguir. Lo que queda está en:\n", L"Some of your wallpapers and settings could not be deleted: another program has one open, or you chose not to go on. What is left is in:\n") + DataDir());      // lo último: a partir de aquí nada puede volver a escribir ajustes ni registro
    if (!Erase(InstallDir())) { sorry(Tr(L"Windows tiene cogido el programa y no se ha podido quitar del todo. Reinicia el PC y desinstálalo otra vez desde Ajustes > Aplicaciones.", L"Windows is still using the program, so it could not be removed completely. Restart the PC and uninstall it again from Settings > Apps.")); return 1; }      // sigue en la lista de Windows, para poder repetirlo
    RegDeleteKeyW(HKEY_CURRENT_USER, Key().c_str()); return 0;
}

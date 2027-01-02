// El programa se instala solo: el mismo .exe se copia a la carpeta de programas del usuario, sin permisos de administrador y sin descargar nada.
#include "common.h"
#include <shellapi.h>
#include <shlobj_core.h>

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

// El vigilante que esté en marcha se cierra al final, con todo ya en su sitio: si algo falla, el fondo ni se entera.
bool Install(bool desktopIcon, bool startWithPc, bool rightClick) {
    auto dir = InstallDir(), exe = dir + kExe, old = dir + kOld; if (dir.empty() || Installed()) return false;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); SHCreateDirectoryExW(nullptr, dir.substr(0, dir.size() - 1).c_str(), nullptr);
    bool had = Exists(exe);      // un programa en marcha no se puede borrar, pero sí apartar
    if (had && !MoveFileExW(exe.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) {      // el apartado de otra vez sigue en marcha
        bool on = FindWindowW(HOST_CLASS, nullptr) != nullptr; Shut(HOST_CLASS);
        if (!MoveFileExW(exe.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) { Log(L"Instalar: no se pudo apartar la versión anterior, error %lu", GetLastError()); if (on) if (HANDLE h = Launch(L"--silencio")) CloseHandle(h); return false; }
    }
    auto link = LinkIn(FOLDERID_Programs); const wchar_t* step = L"copiar el programa"; bool ok = CopyFileW(ExePath().c_str(), exe.c_str(), TRUE) != 0; DWORD why = GetLastError();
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
    return 0;
}

// Quita solo los archivos del programa. Uno en marcha, como este mismo, no se puede borrar pero sí apartar: acaba en la carpeta temporal del mismo disco, que limpia Windows.
// Dejarlo para el próximo arranque (MOVEFILE_DELAY_UNTIL_REBOOT) pediría permisos de administrador, y borrarlo desde otro proceso exigiría dejar allí otra copia igual.
static bool Erase(const std::wstring& dir) {
    auto away = Folder(FOLDERID_LocalAppData) + L"Temp\\"; SetCurrentDirectoryW(away.c_str()); bool gone = true;      // la carpeta de trabajo de un programa no se puede quitar
    for (auto n : {kOld, kExe}) {
        auto f = dir + n, to = away + L"LightWallpapers-quitado-" + std::to_wstring(GetCurrentProcessId()) + (n == kOld ? L"b.exe" : L".exe");
        for (int k = 0; k < 15 && Exists(f) && !DeleteFileW(f.c_str()) && !MoveFileExW(f.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING); k++) Sleep(200);      // un antivirus puede tenerlo un instante
        gone &= !Exists(f);
    }
    for (int k = 0; k < 25 && !RemoveDirectoryW(dir.c_str()) && GetLastError() == ERROR_SHARING_VIOLATION; k++) Sleep(200);      // un proceso auxiliar que aún se está cerrando. Si el usuario guardó algo ahí, se queda
    return gone;
}
// A la papelera, y solo lo que el programa crea. Windows avisa si algo no cabe en ella.
static void DropData() {
    if (!OwnData()) return; auto d = DataDir(); std::wstring from;
    for (auto n : {L"config.ini", L"registro.txt", L"recuperado.crea", L"bloqueo.jpg", L"fondos", L"galeria", L"temporal", L"herramientas", L"compartir"}) if (Exists(d + n)) { from += d + n; from += L'\0'; }
    if (!from.empty()) { SHFILEOPSTRUCTW op{}; op.wFunc = FO_DELETE; op.pFrom = from.c_str(); op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING; if (SHFileOperationW(&op) || op.fAnyOperationsAborted) return; }
    if (!Same(d, InstallDir())) RemoveDirectoryW(d.c_str());
}

int RunUninstall(bool quiet) {
    if (!Safe()) return 1; bool wipe = false; auto title = Name();
    if (!quiet) {
        if (MessageBoxW(nullptr, Tr(L"Se quitará Light Wallpapers de este PC y volverá tu fondo de siempre.", L"Light Wallpapers will be removed from this PC and your usual wallpaper comes back."), title.c_str(), MB_OKCANCEL | MB_ICONQUESTION | MB_SETFOREGROUND) != IDOK) return 2;
        wipe = MessageBoxW(nullptr, Tr(L"¿Borrar también los fondos que has añadido y tus ajustes?\nIrán a la papelera. Si eliges «No», se quedan por si vuelves.", L"Also delete the wallpapers you added and your settings?\nThey go to the recycle bin. Choose \"No\" to keep them in case you come back."), title.c_str(), MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION | MB_SETFOREGROUND) == IDYES;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); for (auto c : {HOST_CLASS, PANEL_CLASS, CREATOR_CLASS}) Shut(c);
    if (!CfgGet(L"actual", L"").empty()) { CfgSet(L"actual", L"original"); CfgSet(L"pantallas", L"0"); RunApply(true); }      // vacío: nunca llegó a poner un fondo, y no se sabe cuál había
    if (!CfgGet(L"inicio", L"").empty()) SetAutostart(false);      // lo que sea de una copia portátil no se toca
    if (Same(ContextExe(), ExePath())) SetContextMenu(false);
    SetSaver(false); DropLink(LinkIn(FOLDERID_Programs)); DropLink(LinkIn(FOLDERID_Desktop));
    if (wipe) DropData();      // lo último: a partir de aquí nada puede volver a escribir ajustes ni registro
    if (!Erase(InstallDir())) return 1;      // sigue en la lista de Windows, para poder repetirlo
    RegDeleteKeyW(HKEY_CURRENT_USER, Key().c_str()); return 0;
}

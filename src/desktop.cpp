// Todo lo que toca el escritorio de Windows. Cada ajuste es una opción normal de Windows y se puede deshacer.
#include "common.h"
#include <shellapi.h>
#include <shobjidl_core.h>
#include <shlobj_core.h>
#include <wincodec.h>
#include <sddl.h>
#include <taskschd.h>
#include <algorithm>

static HWND DefView();
// anyway: también si el Explorador no ha puesto aún los iconos. Al encender el PC este programa llega antes que él.
bool FindDesktop(DesktopHost& d, bool anyway) {
    HWND prog = FindWindowW(L"Progman", nullptr);
    if (!prog || (!anyway && !DefView())) return false;
    DWORD_PTR res;
    // Pide al Explorador que separe los iconos del fondo.
    SendMessageTimeoutW(prog, 0x052C, 0xD, 1, SMTO_NORMAL, 1000, &res);
    if (GetWindowLongW(prog, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP) {      // Windows 11 24H2 o posterior
        for (int i = 0; i < 40; i++) {
            d = {prog, FindWindowExW(prog, nullptr, L"SHELLDLL_DefView", nullptr), FindWindowExW(prog, nullptr, L"WorkerW", nullptr), true};
            if (d.after && d.worker) return true;
            Sleep(25);
        }
        return d.after != nullptr;
    }
    struct Find { HWND worker = nullptr; } f;                                  // Windows 10 y 11 anteriores
    EnumWindows([](HWND w, LPARAM lp) -> BOOL {
        if (FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr))
            ((Find*)lp)->worker = FindWindowExW(nullptr, w, L"WorkerW", nullptr);
        return TRUE;
    }, (LPARAM)&f);
    d = {f.worker ? f.worker : prog, HWND_BOTTOM, f.worker, false};
    return true;
}

static bool Wallpaper(Com<IDesktopWallpaper>& w) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    return SUCCEEDED(CoCreateInstance(CLSID_DesktopWallpaper, nullptr, CLSCTX_ALL, IID_PPV_ARGS(w.put())));
}
static std::wstring Current(IDesktopWallpaper* w, const wchar_t* monitor) {
    LPWSTR s = nullptr; std::wstring r; if (SUCCEEDED(w->GetWallpaper(monitor, &s)) && s) { r = s; CoTaskMemFree(s); } return r;
}
static std::wstring OriginalCopy(const std::wstring& p, const std::wstring& key) {
    auto n = p.substr(p.find_last_of(L'\\') + 1); auto d = n.find_last_of(L'.');
    return LibraryDir() + L"_original" + key + (d == n.npos ? L"" : n.substr(d));
}
// Una imagen de la biblioteca, de esta o de la de otra copia del programa, es la que ponemos nosotros: nunca es el fondo de siempre.
static bool Ours(const std::wstring& p) {
    auto d = p.substr(0, p.find_last_of(L'\\') + 1); if (!_wcsicmp(d.c_str(), LibraryDir().c_str())) return true;
    return d.size() > 8 && !_wcsicmp(d.c_str() + d.size() - 8, L"\\fondos\\") && Exists(d.substr(0, d.size() - 7) + L"config.ini");
}
// El de verdad: si Windows enseña una imagen nuestra (se han perdido los ajustes, o la puso otra copia del programa), el que esa biblioteca tenía guardado. Vacío si no se sabe.
static std::wstring Genuine(const std::wstring& p, const std::wstring& key) {
    if (p.empty() || !Ours(p)) return p; auto cut = p.find_last_of(L'\\') + 1; auto d = p.substr(0, cut); if (!p.compare(cut, 9, L"_original")) return p;
    for (auto& k : {key, std::wstring()}) {
        wchar_t b[2048]; GetPrivateProfileStringW(L"fondo", (L"original" + k).c_str(), L"", b, 2048, (d.substr(0, d.size() - 7) + L"config.ini").c_str()); if (*b && !Ours(b) && Exists(b)) return b;
        WIN32_FIND_DATAW f; if (HANDLE h = FindFirstFileW((d + L"_original" + k + L".*").c_str(), &f); h != INVALID_HANDLE_VALUE) { FindClose(h); return d + f.cFileName; }
    }
    return L"";
}
// El primer día se recuerda el fondo que había, también si era distinto en cada pantalla, y se guarda una copia para poder volver siempre.
void RememberOriginal() {
    CreateDirectoryW(LibraryDir().c_str(), nullptr);
    auto keep = [](const std::wstring& p, const std::wstring& key) { if (!p.empty() && Exists(p)) CopyFileW(p.c_str(), OriginalCopy(p, key).c_str(), TRUE); };
    if (CfgGet(L"actual", L"").empty()) {
        Com<IDesktopWallpaper> w; if (!Wallpaper(w)) return;
        auto same = Current(w, nullptr), all = Genuine(same, L""); CfgSet(L"original", all);
        if (same.empty() || same != all) for (auto& m : Monitors()) if (auto p = Genuine(same.empty() ? Current(w, m.device.c_str()) : same, L"_" + m.key); !p.empty() && p != all) { CfgSet((L"original_" + m.key).c_str(), p); keep(p, L"_" + m.key); }
    }
    keep(CfgGet(L"original", L""), L"");
}
std::wstring OriginalFor(const std::wstring& key) {
    auto k = L"_" + key; auto p = CfgGet((L"original" + k).c_str(), L""); if (p.empty()) { p = CfgGet(L"original", L""); k = L""; }
    return p.empty() || Exists(p) ? p : OriginalCopy(p, k);      // si el archivo del usuario ya no está, vale la copia
}

static bool ImageSize(const std::wstring& p, UINT& w, UINT& h) {
    Com<IWICImagingFactory> f; Com<IWICBitmapDecoder> d; Com<IWICBitmapFrameDecode> b; w = h = 0;
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put()))) && SUCCEEDED(f->CreateDecoderFromFilename(p.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put())) && SUCCEEDED(d->GetFrame(0, b.put())) && SUCCEEDED(b->GetSize(&w, &h)) && w && h;
}
// La imagen fija que le toca a una pantalla: la del propio fondo si ya encaja, o una hecha a medida, sin recortes ni deformaciones.
static std::wstring StillFor(const std::wstring& id, int w, int h, int fit) {
    if (id.rfind(L"escena:", 0) == 0) return PosterPath(id, w, h);
    auto base = PosterPath(id, 0, 0); UINT iw, ih; if (LookOf(id).any() || IsCreation(id) || Exists(TouchPath(id))) return PosterPath(id, w, h, fit);
    return fit == FIT_FILL || !ImageSize(base, iw, ih) || SameShape(iw, ih, w, h) ? base : PosterPath(id, w, h, fit);
}

// Deja en Windows una imagen fija idéntica al comienzo de la animación. Debajo del reproductor no se ve;
// así, si se apaga, no se nota. Va en un proceso aparte para que ni el panel ni el vigilante esperen.
int RunApply(bool quiet) {
    CreateDirectoryW(LibraryDir().c_str(), nullptr); auto mons = Monitors(); if (mons.empty()) return 1; bool moving = true, plain = true; for (auto& m : mons) moving &= NeedsPlayer(WallpaperFor(m)) && !OptionsOf(m).still;
    auto tell = [skip = quiet || mons[0].device.empty()] { if (skip) return; if (HWND h = FindWindowW(HOST_CLASS, nullptr)) { DWORD_PTR r; SendMessageTimeoutW(h, WMA_RELOAD, 0, 0, SMTO_ABORTIFHUNG, 3000, &r); } };
    if (moving) { tell(); LowImpact(); if (!quiet) Sleep(1500); }      // el reproductor lo tapa todo: empieza ya, y lo demás se hace cuando termine el cambio
    HANDLE one = CreateMutexW(nullptr, FALSE, L"Local\\LightWallpapersAplicar"); WaitForSingleObject(one, 15000); bool span = Layout() == LAY_SPAN && mons.size() > 1; RECT all = Bounds(mons);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    struct Want { std::wstring id, path; int w, h, fit = 0; }; std::vector<Want> want;
    for (auto& m : mons) {
        auto r = span ? all : m.rc; Want x{WallpaperFor(m), L"", r.right - r.left, r.bottom - r.top};
        auto o = OptionsOf(m); x.fit = span ? FIT_FILL : o.fit; x.path = x.id == L"original" ? OriginalFor(m.key) : StillFor(x.id, x.w, x.h, x.fit); plain &= x.id == L"original"; want.push_back(x);
    }

    bool fresh = false;
    for (auto& x : want) if (x.id != L"original" && !Exists(x.path) && x.id.find(L'"') == x.id.npos)      // un nombre con comillas colaría órdenes
        if (HANDLE p = Launch(L"--captura \"" + x.id + L"\" \"" + x.path + L"\" -1 " + std::to_wstring(x.w) + L" " + std::to_wstring(x.h) + L" " + std::to_wstring(x.fit))) { WaitForSingleObject(p, 15000); CloseHandle(p); fresh = true; }
    if (mons[0].device.empty()) {      // pantallas simuladas: solo se apunta lo que se haría
        for (size_t i = 0; i < want.size(); i++) Log(L"Pantalla %d: %s -> %s", int(i + 1), want[i].id.c_str(), want[i].path.c_str());
        CfgSet(L"vistas", ScreensMark()); ReleaseMutex(one); return 0;
    }
    Com<IDesktopWallpaper> w; bool ok = Wallpaper(w);
    if (ok) {
        DESKTOP_WALLPAPER_POSITION now = DWPOS_FILL; w->GetPosition(&now); auto saved = CfgGet(L"posicion", L"");
        if (!plain && saved.empty()) CfgSet(L"posicion", std::to_wstring(now));
        auto pos = !plain ? (span ? DWPOS_SPAN : DWPOS_FILL) : saved.empty() ? now : (DESKTOP_WALLPAPER_POSITION)_wtoi(saved.c_str());
        if (plain && !saved.empty()) CfgSet(L"posicion", L"");
        if (pos != now) w->SetPosition(pos);
        bool same = true; for (auto& x : want) same &= x.path == want[0].path;
        auto put = [&](const wchar_t* dev, const std::wstring& p) { if ((fresh || Current(w, dev) != p) && Exists(p)) ok &= SUCCEEDED(w->SetWallpaper(dev, p.c_str())); };
        if (same && want[0].path.empty()) SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, (PVOID)L"", SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);     // quien tenía un color liso lo recupera
        else if (same) put(nullptr, want[0].path);
        else for (size_t i = 0; i < want.size(); i++) if (!mons[i].device.empty()) put(mons[i].device.c_str(), want[i].path);
    }
    if (!ok) Log(L"No se pudo cambiar la imagen fija de Windows");
    if (!moving) tell();
    CfgSet(L"vistas", ScreensMark());
    ReleaseMutex(one); return ok ? 0 : 1;
}

// Siguiente de la rotación: los de la lista elegida, los favoritos o, si no hay ninguno, todos los animados («*»).
// Los últimos fondos, para poder volver atrás.
void Remember(const std::wstring& id) { if (id.empty() || Layout() == LAY_EACH) return; auto s = CfgGet(L"atras", L""); if (s.substr(0, s.find(L'|')) == id) return; s = id + (s.empty() ? L"" : L"|" + s); size_t at = 0; for (int k = 0; k < 10 && at != s.npos; k++) at = s.find(L'|', at ? at + 1 : 0); if (at != s.npos) s.resize(at); CfgSet(L"atras", s); }
int RunBack() {
    auto s = CfgGet(L"atras", L""), now = CfgGet(L"actual", L""); auto all = Library(); while (!s.empty()) { auto k = s.find(L'|'); auto id = s.substr(0, k); s = k == s.npos ? L"" : s.substr(k + 1); if (id == now || (id != L"original" && std::none_of(all.begin(), all.end(), [&](auto& i) { return i.id == id; }))) continue;
        CfgSet(L"atras", s); CfgSet(L"actual", id); if (Layout() == LAY_EACH) for (auto& m : Monitors()) CfgSet((L"pantalla_" + m.key).c_str(), id); CfgSet(L"rotado", std::to_wstring(Minutes())); return RunApply(false); }
    CfgSet(L"atras", L""); return 0;
}
int RunNext() {
    auto all = Library(); auto from = CfgGet(L"lista", L""); std::vector<std::wstring> ids; if (!from.empty() && from != L"*") for (auto& k : ListOf(from)) if (std::any_of(all.begin(), all.end(), [&](auto& i) { return i.id == k; })) ids.push_back(k);
    if (ids.empty() && from != L"*") for (auto& i : all) if (!CfgIn(L"favoritos", i.id).empty()) ids.push_back(i.id);
    if (ids.empty()) for (auto& i : all) if (IsAnimated(i.id)) ids.push_back(i.id);
    if (ids.empty()) return 0;
    static bool any = CfgInt(L"azar", 0) != 0; LARGE_INTEGER seed; QueryPerformanceCounter(&seed); auto dice = seed.QuadPart / 7;
    auto after = [&](const std::wstring& id) { size_t k = 0; while (k < ids.size() && ids[k] != id) k++; if (any && ids.size() > 2) return ids[(k + 1 + size_t(dice++ % LONGLONG(ids.size() - 1))) % ids.size()]; return ids[k < ids.size() ? (k + 1) % ids.size() : 0]; };
    if (auto mons = Monitors(); Layout() == LAY_EACH) for (auto& m : mons) { auto id = after(WallpaperFor(m)); CfgSet((L"pantalla_" + m.key).c_str(), id); if (m.primary) CfgSet(L"actual", id); }
    else { auto was = CfgGet(L"actual", L""); Remember(was); CfgSet(L"actual", after(was)); }
    CfgSet(L"rotado", std::to_wstring(Minutes()));
    return RunApply(false);
}

// Un juego o un vídeo a pantalla completa. Una ventana maximizada normal deja libre la barra de tareas.
bool HasGame() {
    HWND f = GetForegroundWindow(); RECT r; wchar_t cls[64]; if (!f || !GetWindowRect(f, &r) || !GetClassNameW(f, cls, 64)) return false;
    for (auto s : {L"Progman", L"WorkerW", L"Windows.UI.Core.CoreWindow", L"XamlExplorerHostIslandWindow", L"ForegroundStaging", L"Shell_TrayWnd", L"MultitaskingViewFrame"}) if (!wcscmp(cls, s)) return false;
    if (GetWindowLongW(f, GWL_EXSTYLE) & (WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
    MONITORINFO mi{sizeof mi}; GetMonitorInfoW(MonitorFromWindow(f, MONITOR_DEFAULTTONEAREST), &mi);
    return !(GetWindowLongW(f, GWL_STYLE) & WS_CAPTION) && r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top && r.right >= mi.rcMonitor.right && r.bottom >= mi.rcMonitor.bottom;
}

std::wstring ProgramOf(HWND w) {
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid); HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr; if (!p) return L"";
    wchar_t b[1024]; DWORD n = 1024; bool ok = QueryFullProcessImageNameW(p, 0, b, &n) != 0; CloseHandle(p); if (!ok) return L"";
    std::wstring s(b, n); s = s.substr(s.find_last_of(L'\\') + 1); CharLowerW(s.data()); return s;
}

static HWND DefView() {
    HWND v = FindWindowExW(FindWindowW(L"Progman", nullptr), nullptr, L"SHELLDLL_DefView", nullptr);
    for (HWND w = nullptr; !v && (w = FindWindowExW(nullptr, w, L"WorkerW", nullptr));)
        v = FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr);
    return v;
}
bool IconsHidden() { HWND l = FindWindowExW(DefView(), nullptr, L"SysListView32", nullptr); return l && !IsWindowVisible(l); }
void ToggleIcons() { DWORD_PTR r; SendMessageTimeoutW(DefView(), WM_COMMAND, 0x7402, 0, SMTO_ABORTIFHUNG, 1000, &r); }

bool TaskbarAutoHide() { APPBARDATA a{sizeof a}; return SHAppBarMessage(ABM_GETSTATE, &a) & ABS_AUTOHIDE; }
void SetTaskbarAutoHide(bool on) {
    APPBARDATA a{sizeof a}; a.hWnd = FindWindowW(L"Shell_TrayWnd", nullptr);
    a.lParam = on ? ABS_AUTOHIDE : ABS_ALWAYSONTOP; SHAppBarMessage(ABM_SETSTATE, &a);
}

static const wchar_t* kTheme = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
static const wchar_t* kDesk  = L"Control Panel\\Desktop";
static const wchar_t* kRun   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static DWORD RegGet(const wchar_t* k, const wchar_t* v, DWORD def) {
    DWORD d = def, n = sizeof d;
    return RegGetValueW(HKEY_CURRENT_USER, k, v, RRF_RT_REG_DWORD, nullptr, &d, &n) ? def : d;
}
static void RegPut(const wchar_t* k, const wchar_t* v, DWORD d) { RegSetKeyValueW(HKEY_CURRENT_USER, k, v, REG_DWORD, &d, sizeof d); }
static void ThemeChanged() {
    DWORD_PTR r;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 200, &r);
}
bool DarkMode()     { return !RegGet(kTheme, L"AppsUseLightTheme", 1); }
void SetDarkMode(bool on) { RegPut(kTheme, L"AppsUseLightTheme", !on); RegPut(kTheme, L"SystemUsesLightTheme", !on); ThemeChanged(); }
bool Transparency() { return RegGet(kTheme, L"EnableTransparency", 1); }
void SetTransparency(bool on) { RegPut(kTheme, L"EnableTransparency", on); ThemeChanged(); }
bool AutoAccent()   { return RegGet(kDesk, L"AutoColorization", 0); }
void SetAutoAccent(bool on) { RegPut(kDesk, L"AutoColorization", on); ThemeChanged(); }

bool WindowAnimations() { BOOL b = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &b, 0); return b; }
void SetWindowAnimations(bool on) {
    SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0, (PVOID)(ULONG_PTR)on, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    ANIMATIONINFO a{sizeof a, on};
    SystemParametersInfoW(SPI_SETANIMATION, sizeof a, &a, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
}

static std::wstring DeskGet(const wchar_t* v); static void DeskPut(const wchar_t* v, const std::wstring& s);
static const wchar_t* kValue = L"LightWallpapers";
static bool HasRun(const wchar_t* v) { return RegGetValueW(HKEY_CURRENT_USER, kRun, v, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS; }
// Abrir con Windows. La lista de inicio va en cola y de uno en uno: con muchos programas, el último espera más de un minuto.
// Una tarea de inicio de sesión no hace cola. Es del propio usuario y no pide permisos; si el equipo no la admite, vale la lista.
static const wchar_t* kAllowed = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
static bool Listed() {      // en la lista, y sin que el usuario lo haya apagado en el Administrador de tareas
    BYTE b[64]; DWORD n = sizeof b; return !Trial() && HasRun(kValue) && !(!RegGetValueW(HKEY_CURRENT_USER, kAllowed, kValue, RRF_RT_REG_BINARY, nullptr, b, &n) && n && (b[0] & 1));
}
struct Text_ { BSTR b; Text_(const std::wstring& s) : b(SysAllocString(s.c_str())) {} Text_(const Text_&) = delete; ~Text_() { SysFreeString(b); } operator BSTR() const { return b; } };
static std::wstring TaskName() { wchar_t u[257] = L""; DWORD n = 257; GetUserNameW(u, &n); return std::wstring(Trial() ? L"Light Wallpapers prueba - " : L"Light Wallpapers - ") + u; }
static bool Tasks(Com<ITaskFolder>& f) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); Com<ITaskService> s; VARIANT no{};
    return SUCCEEDED(CoCreateInstance(__uuidof(TaskScheduler), nullptr, CLSCTX_INPROC_SERVER, __uuidof(ITaskService), (void**)s.put())) && SUCCEEDED(s->Connect(no, no, no, no)) && SUCCEEDED(s->GetFolder(Text_(L"\\"), f.put()));
}
static bool HasTask() { Com<ITaskFolder> f; Com<IRegisteredTask> t; VARIANT_BOOL on = VARIANT_FALSE; return Tasks(f) && SUCCEEDED(f->GetTask(Text_(TaskName()), t.put())) && SUCCEEDED(t->get_Enabled(&on)) && on; }
static std::wstring UserSid() {
    std::wstring r; HANDLE t; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return r; BYTE b[256]; DWORD n; LPWSTR s;
    if (GetTokenInformation(t, TokenUser, b, sizeof b, &n) && ConvertSidToStringSidW(((TOKEN_USER*)b)->User.Sid, &s)) { r = s; LocalFree(s); } CloseHandle(t); return r;
}
static bool PutTask() {
    auto safe = [](const std::wstring& s) { std::wstring r; for (auto c : s) if (c == L'&') r += L"&amp;"; else if (c == L'<') r += L"&lt;"; else r += c; return r; }; auto who = UserSid(); if (who.empty()) return false;
    auto xml = L"<?xml version=\"1.0\" encoding=\"UTF-16\"?><Task version=\"1.4\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\"><RegistrationInfo><Description>" + std::wstring(Tr(L"Pone tu fondo animado al iniciar sesión. Se quita desde Light Wallpapers, en Ajustes.", L"Starts your animated wallpaper when you sign in. Turn it off in Light Wallpapers, Settings.")) +
        L"</Description></RegistrationInfo><Triggers><LogonTrigger><UserId>" + who + L"</UserId></LogonTrigger></Triggers><Principals><Principal id=\"A\"><UserId>" + who + L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>LeastPrivilege</RunLevel></Principal></Principals>"
        L"<Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy><DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries><AllowHardTerminate>false</AllowHardTerminate><ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>4</Priority><UseUnifiedSchedulingEngine>true</UseUnifiedSchedulingEngine></Settings>"
        L"<Actions Context=\"A\"><Exec><Command>" + safe(ExePath()) + L"</Command><Arguments>--silencio</Arguments><WorkingDirectory>" + safe(BaseDir()) + L"</WorkingDirectory></Exec></Actions></Task>";
    Com<ITaskFolder> f; Com<IRegisteredTask> t; VARIANT no{}; if (!Tasks(f)) return false; HRESULT hr = f->RegisterTask(Text_(TaskName()), Text_(xml), TASK_CREATE_OR_UPDATE, no, no, TASK_LOGON_INTERACTIVE_TOKEN, no, t.put()); if (FAILED(hr)) Log(L"Tarea de inicio: 0x%08lX; se usa la lista de inicio", hr); return SUCCEEDED(hr);
}
static int g_auto = -1;      // preguntarlo cuesta unos milisegundos: se hace una vez
bool Autostart() { if (g_auto < 0) g_auto = HasTask() || Listed(); return g_auto == 1; }
void SetAutostart(bool on) {
    g_auto = on; if (!Trial()) RegDeleteKeyValueW(HKEY_CURRENT_USER, kAllowed, kValue);
    if (on && PutTask()) { CfgSet(L"inicio", ExePath()); if (!Trial()) RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, kValue); return; }
    if (on) { std::wstring c = L"\"" + ExePath() + L"\" --silencio"; if (!Trial()) RegSetKeyValueW(HKEY_CURRENT_USER, kRun, kValue, REG_SZ, c.c_str(), DWORD((c.size() + 1) * 2)); CfgSet(L"inicio", L"lista"); return; }
    Com<ITaskFolder> f; if (Tasks(f)) f->DeleteTask(Text_(TaskName()), 0); if (!Trial()) RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, kValue); CfgSet(L"inicio", L"");
}
// ¿Hay que rehacer el arranque? Viene de una versión que usaba la lista, o el programa ha cambiado de carpeta. Si la otra copia sigue
// en su sitio, el arranque es suyo: abrir un segundo ejemplar, recién descargado o de prueba, no se lo quita.
static std::wstring RunExe() { wchar_t b[2048] = L""; DWORD n = sizeof b; RegGetValueW(HKEY_CURRENT_USER, kRun, kValue, RRF_RT_REG_SZ, nullptr, b, &n); std::wstring s = b; if (s.empty() || s[0] != L'"') return s; return s.substr(1, s.find(L'"', 1) - 1); }
static bool Mine(const std::wstring& exe) { return !_wcsicmp(exe.c_str(), ExePath().c_str()); }
bool StaleAutostart() { auto was = CfgGet(L"inicio", L""); if (Listed()) { auto run = RunExe(); return Mine(run) ? was != L"lista" : !Exists(run); } return !was.empty() && was != L"lista" && !Mine(was) && !Exists(was); }
static std::wstring TaskExe() {
    Com<ITaskFolder> f; Com<IRegisteredTask> t; Com<ITaskDefinition> d; Com<IActionCollection> c; Com<IAction> a; Com<IExecAction> e; BSTR p = nullptr;
    if (!Tasks(f) || FAILED(f->GetTask(Text_(TaskName()), t.put())) || FAILED(t->get_Definition(d.put())) || FAILED(d->get_Actions(c.put())) || FAILED(c->get_Item(1, a.put())) || FAILED(a->QueryInterface(IID_PPV_ARGS(e.put()))) || FAILED(e->get_Path(&p)) || !p) return L"";
    std::wstring r = p; SysFreeString(p); return r;
}
// ¿Lo que se abre al iniciar sesión es esta misma copia? Lo dice Windows, aunque se hayan perdido los ajustes.
bool StartsHere() { return (!Trial() && Mine(RunExe())) || Mine(TaskExe()); }
// A qué copias del programa llevan el arranque, el clic derecho y el salvapantallas de este usuario.
std::vector<std::wstring> LinkedExes() { return {TaskExe(), RunExe(), ContextExe(), DeskGet(L"SCRNSAVE.EXE")}; }
int RunFix() { LowImpact(); if (Autostart()) SetAutostart(true); else CfgSet(L"inicio", L""); return 0; }
static bool HasRare();
// Si se ha movido el programa de carpeta, lo demás sigue funcionando.
void FixPaths() {
    if (auto was = ContextExe(); !was.empty() && (Mine(was) ? !HasRare() : !Exists(was))) SetContextMenu(true);      // ha cambiado de carpeta, o lo puso una versión con menos formatos
    if (auto was = DeskGet(L"SCRNSAVE.EXE"); CfgInt(L"salva", 0) && !Saver() && was.find(L"LightWallpapers.exe") != std::wstring::npos && !Exists(was)) DeskPut(L"SCRNSAVE.EXE", ExePath());
}

// Clic derecho sobre un vídeo o una imagen en el Explorador: se pone de fondo y se abre en «Personalizar». Solo para este usuario; al
// apagarlo no queda nada. Windows ya sabe cuáles son vídeos e imágenes; los formatos que no conoce se apuntan uno a uno.
static const std::wstring kFiles = L"Software\\Classes\\SystemFileAssociations\\";
static std::wstring Verb() { return Trial() ? L"\\shell\\LightWallpapersPrueba" : L"\\shell\\LightWallpapers"; }
static const wchar_t* const kUsual[] = {L".mp4", L".m4v", L".mov", L".avi", L".wmv", L".gif", L".jpg", L".jpeg", L".png", L".bmp"};
static const wchar_t* const kRare[] = {L".mkv", L".webm", L".flv", L".f4v", L".vob", L".ogv", L".divx", L".mxf", L".ts", L".m2ts", L".mts", L".3gp", L".3g2", L".asf", L".mpg", L".mpeg", L".webp", L".avif", L".jxl", L".heic", L".heif", L".jxr", L".dds", L".crea"};
static bool HasRare() { HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, (L"Software\\Classes\\" + std::wstring(Trial() ? L"LightWallpapersPrueba.Fondo" : L"LightWallpapers.Fondo")).c_str(), 0, KEY_READ, &k)) return false; RegCloseKey(k); return true; }
std::wstring ContextExe() { wchar_t b[1024] = L""; DWORD n = sizeof b; RegGetValueW(HKEY_CURRENT_USER, (kFiles + L"video" + Verb()).c_str(), L"Icon", RRF_RT_REG_SZ, nullptr, b, &n); return b; }      // a qué copia del programa lleva el menú
bool ContextMenu() { HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, (kFiles + L"video" + Verb()).c_str(), 0, KEY_READ, &k)) return false; RegCloseKey(k); return true; }
// Las claves que se crearon para colgar algo de ellas, y las de encima, si se han quedado sin nada dentro. Las que usa otro programa no se tocan.
static void DropEmpty(std::wstring k, int levels) {
    for (; levels--; k.resize(k.find_last_of(L'\\'))) {
        HKEY h; DWORD keys = 1, vals = 1; if (RegOpenKeyExW(HKEY_CURRENT_USER, k.c_str(), 0, KEY_READ, &h)) continue;
        if (RegQueryInfoKeyW(h, nullptr, nullptr, nullptr, &keys, nullptr, nullptr, &vals, nullptr, nullptr, nullptr, nullptr)) keys = 1; RegCloseKey(h); if (keys || vals || RegDeleteKeyW(HKEY_CURRENT_USER, k.c_str())) return;
    }
}
void SetContextMenu(bool on) {
    std::vector<std::wstring> all{L"video", L"image"}; for (auto e : kRare) { wchar_t t[32] = L""; DWORD n = sizeof t; RegGetValueW(HKEY_CLASSES_ROOT, e, L"PerceivedType", RRF_RT_REG_SZ, nullptr, t, &n); if (!on || (_wcsicmp(t, L"video") && _wcsicmp(t, L"image"))) all.push_back(e); }
    for (auto& a : all) {
        auto k = kFiles + a + Verb(); if (!on) { RegDeleteTreeW(HKEY_CURRENT_USER, k.c_str()); DropEmpty(kFiles + a + L"\\shell", 3); continue; }
        auto put = [&](const std::wstring& key, const wchar_t* name, const std::wstring& v) { RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, v.c_str(), DWORD((v.size() + 1) * 2)); };
        put(k, nullptr, Tr(L"Poner como fondo animado", L"Set as animated wallpaper")); put(k, L"Icon", ExePath()); put(k + L"\\command", nullptr, L"\"" + ExePath() + L"\" --anadir \"%1\"");
    }
    // Windows 11 esconde ese menú en «Mostrar más opciones». En el primero sí sale «Abrir con», así que el programa se ofrece también ahí. No cambia con qué se abre cada archivo.
    std::wstring cls = L"Software\\Classes\\", id = Trial() ? L"LightWallpapersPrueba.Fondo" : L"LightWallpapers.Fondo"; auto set = [](const std::wstring& key, const wchar_t* name, const std::wstring& v) { RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, v.c_str(), DWORD((v.size() + 1) * 2)); };
    if (on) { set(cls + id, nullptr, Tr(L"Fondo animado", L"Animated wallpaper")); set(cls + id + L"\\Application", L"ApplicationName", Tr(L"Light Wallpapers (poner de fondo)", L"Light Wallpapers (set as wallpaper)")); set(cls + id + L"\\Application", L"ApplicationIcon", ExePath() + L",0"); set(cls + id + L"\\shell\\open\\command", nullptr, L"\"" + ExePath() + L"\" --anadir \"%1\""); } else RegDeleteTreeW(HKEY_CURRENT_USER, (cls + id).c_str());
    std::vector<const wchar_t*> ext(std::begin(kUsual), std::end(kUsual)); ext.insert(ext.end(), std::begin(kRare), std::end(kRare)); for (auto e : ext) { auto k = cls + e + L"\\OpenWithProgids"; if (on) set(k, id.c_str(), L""); else { RegDeleteKeyValueW(HKEY_CURRENT_USER, k.c_str(), id.c_str()); DropEmpty(k, 2); } }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

std::wstring ScreenName(const Monitor& m) {
    UINT32 np = 0, nm = 0; if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm)) return L"";
    std::vector<DISPLAYCONFIG_PATH_INFO> p(np); std::vector<DISPLAYCONFIG_MODE_INFO> q(nm); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p.data(), &nm, q.data(), nullptr)) return L"";
    for (UINT32 i = 0; i < np; i++) {
        DISPLAYCONFIG_TARGET_DEVICE_NAME t{}; t.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof t, p[i].targetInfo.adapterId, p[i].targetInfo.id};
        if (!DisplayConfigGetDeviceInfo(&t.header) && !_wcsicmp(t.monitorDevicePath, m.device.c_str())) return t.monitorFriendlyDeviceName;
    }
    return L"";
}

// Salvapantallas de Windows. Al apagarlo se devuelve el que hubiera.
static std::wstring DeskGet(const wchar_t* v) { wchar_t b[1024] = L""; DWORD n = sizeof b; RegGetValueW(HKEY_CURRENT_USER, kDesk, v, RRF_RT_REG_SZ, nullptr, b, &n); return b; }
static void DeskPut(const wchar_t* v, const std::wstring& s) { RegSetKeyValueW(HKEY_CURRENT_USER, kDesk, v, REG_SZ, s.c_str(), DWORD((s.size() + 1) * 2)); }
bool Saver() { return !_wcsicmp(DeskGet(L"SCRNSAVE.EXE").c_str(), ExePath().c_str()); }
void SetSaver(bool on) {
    if (on == Saver()) return;
    if (on) { CfgSet(L"salva_antes", DeskGet(L"SCRNSAVE.EXE")); DeskPut(L"SCRNSAVE.EXE", ExePath()); if (_wtoi(DeskGet(L"ScreenSaveTimeOut").c_str()) < 60) SystemParametersInfoW(SPI_SETSCREENSAVETIMEOUT, 300, nullptr, SPIF_UPDATEINIFILE); }
    else if (auto was = CfgGet(L"salva_antes", L""); was.empty()) RegDeleteKeyValueW(HKEY_CURRENT_USER, kDesk, L"SCRNSAVE.EXE"); else DeskPut(L"SCRNSAVE.EXE", was);
    SystemParametersInfoW(SPI_SETSCREENSAVEACTIVE, on || !DeskGet(L"SCRNSAVE.EXE").empty(), nullptr, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
}

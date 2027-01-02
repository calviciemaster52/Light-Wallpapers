// Vigilante: icono junto al reloj y decisión de cuándo se anima el fondo.
// No carga Direct3D ni Media Foundation. Casi siempre está dormido esperando avisos de Windows.
#include "common.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <wtsapi32.h>
#include <algorithm>
#include <iterator>
#include <utility>

static const GUID kPower = {0x5d3e9a59,0xe9d5,0x4b00,{0xa6,0xbd,0xff,0x34,0xff,0x51,0x65,0x48}}, kSaver = {0xe00958c0,0xc213,0x4ace,{0xac,0x77,0xfe,0xcc,0xed,0x2e,0xee,0xa5}};
static const GUID kDisplayState = {0x6fe69556,0x704a,0x47a0,{0x8f,0x24,0xc2,0x8d,0x93,0x6f,0xda,0x47}};
enum { T_CHECK = 1, T_POLL, T_SLEEP, T_TRIM, T_OLD, T_FRONT, T_NEXT, T_SCREENS, T_DAY, T_TRAY, T_LATER, T_AWAY, T_HOUR, T_NEWS };
enum { M_PANEL = 10, M_PAUSE, M_NEXT, M_SOUND, M_QUIT, M_BACK, M_HOUR, M_NEWS, M_FAV = 100 };
enum { K_PAUSE = 1, K_NEXT, K_PANEL, K_BACK };

static struct {
    HINSTANCE hi; HWND wnd, player, oldPlayer; HANDLE proc, job, oldProc;
    std::vector<Monitor> mons; LONG animated = 0, seen = 0, sent = 0; bool onBattery = false, stopOnBattery = true, stopOnGame = true;
    bool visible = true, manual = false, locked = false, displayOff = false, failed = false;
    bool saver = false, starting = false; bool sleeping = false;
    int failures = 0, stalls = 0, burst = 0; ULONGLONG falls[2]{}, started = 0, startMs = 0, eventAt = 0, shellAt = 0; UINT taskbarMsg = 0;
    HANDLE panel = nullptr; ULONGLONG asked = 0; bool calm = false, news = false;      // news: el aviso que se ve es el de la versión nueva
    ULONGLONG born = GetTickCount64(); bool thrift = false; int card = 0; std::vector<std::wstring> rules, quiets; bool rule = false, hush = false, away = false; UINT awayAfter = 0; HWND ruleWnd = nullptr;      // rules: programas que paran el fondo; quiets: los que solo lo callan; away: nadie toca el PC desde hace rato
} H;

// ---------- ¿Se ve el escritorio? ----------
struct Cover { HRGN rgn; };

static BOOL CALLBACK CoverProc(HWND w, LPARAM lp) {
    auto& c = *(Cover*)lp;
    if (!IsWindowVisible(w) || IsIconic(w)) return TRUE;
    LONG ex = GetWindowLongW(w, GWL_EXSTYLE);
    if (ex & WS_EX_TRANSPARENT) return TRUE;             // capas que dejan pasar el ratón
    int cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked) return TRUE;
    if (ex & WS_EX_LAYERED) {                            // solo cuenta si es opaca con seguridad
        BYTE alpha = 0; DWORD fl = 0; COLORREF k;
        if (!GetLayeredWindowAttributes(w, &k, &alpha, &fl) || (fl & LWA_COLORKEY) || ((fl & LWA_ALPHA) && alpha < 250))
            return TRUE;
    }
    wchar_t cls[64]; GetClassNameW(w, cls, 64);
    for (auto s : {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd",
                   L"Windows.UI.Core.CoreWindow", L"XamlExplorerHostIslandWindow"})
        if (!wcscmp(cls, s)) return TRUE;
    RECT r;
    if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) GetWindowRect(w, &r);
    if (r.right <= r.left || r.bottom <= r.top) return TRUE;
    HRGN t = CreateRectRgnIndirect(&r);
    int left = CombineRgn(c.rgn, c.rgn, t, RGN_DIFF);
    DeleteObject(t);
    return left != NULLREGION;                           // todo tapado: no hace falta seguir
}

static double Area(HRGN r) {
    DWORD n = GetRegionData(r, 0, nullptr);
    std::vector<BYTE> b(n);
    if (!n || !GetRegionData(r, n, (RGNDATA*)b.data())) return 0;
    auto d = (RGNDATA*)b.data(); auto q = (RECT*)d->Buffer; double a = 0;
    for (DWORD i = 0; i < d->rdh.nCount; i++) a += double(q[i].right - q[i].left) * (q[i].bottom - q[i].top);
    return a;
}

// Pantallas donde se ve al menos ese tanto por ciento del escritorio, un bit por pantalla.
static LONG VisibleScreens(int percent) {
    HRGN r = CreateRectRgn(0, 0, 0, 0), t = CreateRectRgn(0, 0, 0, 0); LONG seen = 0;
    for (auto& m : H.mons) { SetRectRgn(t, m.work.left, m.work.top, m.work.right, m.work.bottom); CombineRgn(r, r, t, RGN_OR); }
    Cover c{r};
    // Lo normal es que la ventana de delante lo tape todo: así se evita recorrer las demás.
    HWND f = GetForegroundWindow();
    if (!f || CoverProc(f, (LPARAM)&c)) {
        EnumWindows(CoverProc, (LPARAM)&c);
        for (size_t i = 0; i < H.mons.size(); i++) {
            auto& w = H.mons[i].work; SetRectRgn(t, w.left, w.top, w.right, w.bottom); CombineRgn(t, t, r, RGN_AND);
            if (Area(t) * 100 >= percent * double(w.right - w.left) * (w.bottom - w.top)) seen |= 1 << i;
        }
    }
    DeleteObject(r); DeleteObject(t); return seen;
}

// ---------- Reproductor ----------
static void DropOld() {
    if (!H.oldProc) return;
    if (H.oldPlayer) PostMessageW(H.oldPlayer, WM_CLOSE, 0, 0); else TerminateProcess(H.oldProc, 0);
    CloseHandle(H.oldProc); H.oldProc = nullptr; H.oldPlayer = nullptr;
}
static void StopPlayer() {
    DropOld();
    KillTimer(H.wnd, T_SLEEP); H.sleeping = false;
    if (!H.proc) return;
    if (H.player) PostMessageW(H.player, WM_CLOSE, 0, 0);
    if (!H.player || WaitForSingleObject(H.proc, 600) == WAIT_TIMEOUT) TerminateProcess(H.proc, 0);
    CloseHandle(H.proc); H.proc = nullptr; H.player = nullptr; H.starting = false;
}

static HANDLE Spawn(const std::wstring& args, DWORD flags, HANDLE job) {
    std::wstring cmd = L"\"" + ExePath() + L"\" " + args;
    STARTUPINFOEXW si{}; si.StartupInfo.cb = sizeof si; PROCESS_INFORMATION pi{}; SIZE_T n = 0; DWORD alone = PROCESS_CREATION_CHILD_PROCESS_RESTRICTED; std::vector<BYTE> room; bool caged = job != nullptr;
    // Quien abre los archivos de los fondos es el reproductor: no puede poner en marcha ningún otro programa.
    if (caged) { InitializeProcThreadAttributeList(nullptr, 1, 0, &n); room.resize(n); si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)room.data(); caged = InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &n) && UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_CHILD_PROCESS_POLICY, &alone, sizeof alone, nullptr, nullptr); if (!caged) { si.lpAttributeList = nullptr; si.StartupInfo.cb = sizeof si.StartupInfo; } } else si.StartupInfo.cb = sizeof si.StartupInfo;
    BOOL ok = CreateProcessW(ExePath().c_str(), cmd.data(), nullptr, nullptr, FALSE, flags | CREATE_SUSPENDED | (caged ? EXTENDED_STARTUPINFO_PRESENT : 0), nullptr, nullptr, &si.StartupInfo, &pi); if (caged) DeleteProcThreadAttributeList(si.lpAttributeList);
    if (!ok) return nullptr;
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread); CloseHandle(pi.hThread);
    return pi.hProcess;
}

// Segundos desde que se inició la sesión de Windows.
static double SignedIn() { WTSINFOW* i = nullptr; DWORD n = 0; double s = 1e9; if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfo, (LPWSTR*)&i, &n) && i) { s = (i->CurrentTime.QuadPart - i->LogonTime.QuadPart) / 1e7; WTSFreeMemory(i); } return s; }
static void StartPlayer() {
    if (H.proc || H.failed) return;
    H.proc = Spawn(L"--reproductor " + std::to_wstring((ULONG_PTR)H.wnd), ABOVE_NORMAL_PRIORITY_CLASS, H.job);      // solo hasta la primera imagen; después baja él mismo por debajo de todo
    H.started = GetTickCount64(); H.starting = true;
}

static HostState State() {
    if (!H.animated) return HS_STATIC;
    if (H.failed) return HS_ERROR;
    if (H.manual) return HS_MANUAL;
    if (H.onBattery) return HS_BATTERY;
    if (H.rule) return HS_RULE;
    if (!H.proc) return HS_ASLEEP;
    return H.visible ? HS_PLAYING : HS_PAUSED;
}

static void Tray(DWORD op, const wchar_t* balloon = nullptr) {
    NOTIFYICONDATAW n{sizeof n};
    n.hWnd = H.wnd; n.uID = 1; n.uCallbackMessage = WMA_TRAY;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.hIcon = (HICON)LoadImageW(H.hi, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    auto now = State(); auto why = now == HS_MANUAL ? Tr(L"En pausa", L"Paused") : now == HS_BATTERY ? Tr(L"Parado para ahorrar batería", L"Stopped to save battery") : now == HS_RULE ? Tr(L"Parado por el programa que usas", L"Stopped for the app in use") : now == HS_ERROR ? Tr(L"El fondo ha fallado", L"The wallpaper failed") : L""; auto title = TitleOf(CfgGet(L"actual", L"")).substr(0, 60);
    wcsncpy_s(n.szTip, (std::wstring(APP_NAME) + (title.empty() ? L"" : L"\n" + title) + (*why ? std::wstring(L"\n") + why : L"")).c_str(), _TRUNCATE);
    if (balloon) { n.uFlags |= NIF_INFO; wcscpy_s(n.szInfoTitle, APP_NAME); wcscpy_s(n.szInfo, balloon); }
    bool ok = Shell_NotifyIconW(op, &n); if (op == NIM_ADD) { if (ok) KillTimer(H.wnd, T_TRAY); else if (Shell_NotifyIconW(NIM_MODIFY, &n)) KillTimer(H.wnd, T_TRAY); else SetTimer(H.wnd, T_TRAY, 1000, nullptr); }      // recién encendido puede no haber barra de tareas todavía
}

// Lo mira otro proceso que se cierra al acabar: la red no se queda cargada aquí.
static void News() { if (NewsDue() && !HasGame()) if (HANDLE h = Launch(L"--mirar")) CloseHandle(h); }
static void TrimSoon() { SetCoalescableTimer(H.wnd, T_TRIM, 3000, nullptr, 2000); }

// Maximizar o restaurar no genera ningún aviso útil. Escuchar los movimientos trae más de cien por segundo,
// así que se compara la ventana de delante unas pocas veces por segundo: cuesta microsegundos.
struct Front { HWND wnd; RECT rect; bool operator==(const Front& o) const { return wnd == o.wnd && EqualRect(&rect, &o.rect); } };
static Front Foreground() { Front f{GetForegroundWindow()}; if (f.wnd) GetWindowRect(f.wnd, &f.rect); return f; }
static Front g_front;
static void WatchForeground(bool on) {
    if (on) { g_front = Foreground(); SetCoalescableTimer(H.wnd, T_FRONT, 120, nullptr, 40); }
    else KillTimer(H.wnd, T_FRONT);
}

static UINT Idle() { LASTINPUTINFO i{sizeof i}; return GetLastInputInfo(&i) ? GetTickCount() - i.dwTime : 0; }
static void Evaluate() {
    if (!H.animated || H.failed) { KillTimer(H.wnd, T_POLL); WatchForeground(false); StopPlayer(); H.visible = false; return; }

    if (bool gone = H.awayAfter && !H.locked && !H.displayOff && Idle() > H.awayAfter; gone != H.away) { H.away = gone; if (gone) SetCoalescableTimer(H.wnd, T_AWAY, 250, nullptr, 200); else KillTimer(H.wnd, T_AWAY); }      // al volver a tocar el PC sigue en un cuarto de segundo
    bool off = H.manual || H.locked || H.displayOff || H.onBattery || H.away || GetSystemMetrics(SM_REMOTESESSION);
    LONG seen = off ? 0 : VisibleScreens(H.saver ? 60 : 4) & H.animated; bool game = !off && HasGame();
    // Programas con los que el usuario quiere parar el fondo. Solo se mira al cambiar de ventana.
    if (H.rules.empty() && H.quiets.empty()) { H.rule = false; if (std::exchange(H.hush, false) && H.player) PostMessageW(H.player, WMA_TUNE, 2, 0); } else if (HWND f = GetForegroundWindow(); f != H.ruleWnd) {
        H.ruleWnd = f; auto p = ProgramOf(f); H.rule = std::find(H.rules.begin(), H.rules.end(), p) != H.rules.end(); bool hush = std::find(H.quiets.begin(), H.quiets.end(), p) != H.quiets.end(); if (hush != H.hush) { H.hush = hush; if (H.player) PostMessageW(H.player, WMA_TUNE, hush ? 1 : 2, 0); } }
    if ((game && H.stopOnGame) || H.rule) seen = 0;       // toda la gráfica para el juego, aunque se vea otra pantalla
    bool vis = seen != 0;

    // Red de seguridad para cambios sin aviso (por ejemplo, restaurar una ventana).
    // A pantalla completa o bloqueado no hay ni siquiera esa comprobación.
    bool gone = off || (!vis && (game || H.rule));
    if (gone && !H.rule) KillTimer(H.wnd, T_POLL); else SetCoalescableTimer(H.wnd, T_POLL, 2500, nullptr, 1000);
    WatchForeground(!gone || H.rule);

    if (vis) {
        KillTimer(H.wnd, T_SLEEP); H.sleeping = false;
        if (!H.proc) StartPlayer();
        else if (H.player && (!H.visible || H.sent != ~seen)) PostMessageW(H.player, WMA_PAUSE, H.sent = ~seen, 0);     // cada pantalla se detiene por su cuenta
    } else if (H.visible || H.proc) {
        if (H.visible && H.player) PostMessageW(H.player, WMA_PAUSE, H.sent = -1, 0);
        // Juego, vídeo a pantalla completa o PC bloqueado: se cierra y libera todo.
        // Con ventanas normales espera quieto (0 % de procesador y gráfica) para volver al instante.
        if (!gone) { KillTimer(H.wnd, T_SLEEP); H.sleeping = false; }
        else if (H.proc && !H.sleeping) { H.sleeping = true; SetCoalescableTimer(H.wnd, T_SLEEP, 2000, nullptr, 1000); }
    }
    // Al salir de un juego o desbloquear, se deja listo aunque aún haya ventanas delante.
    if (!vis && !gone && !H.proc) StartPlayer();
    if (Tracing() && vis != H.visible)
        Log(L"%s · %d ms tras el último aviso de Windows", vis ? L"se ve el escritorio" : gone ? L"oculto, se cerrará" : L"oculto, quieto", int(GetTickCount64() - H.eventAt));
    H.visible = vis; H.seen = seen;
}

// Comprueba ya mismo y repite unas pocas veces mientras Windows termina de mover o quitar la ventana.
static const UINT kBurst[] = {15, 30, 60, 120, 250, 500};
static void Soon() { H.eventAt = GetTickCount64(); Evaluate(); H.burst = 0; SetTimer(H.wnd, T_CHECK, kBurst[0], nullptr); }
static void CALLBACK OnWinEvent(HWINEVENTHOOK, DWORD, HWND w, LONG obj, LONG, DWORD, DWORD) {
    if (w && obj == OBJID_WINDOW && GetAncestor(w, GA_ROOT) == w) Soon();
}
static void Battery() { SYSTEM_POWER_STATUS p; bool low = GetSystemPowerStatus(&p) && (p.ACLineStatus == 0 || p.SystemStatusFlag == 1); H.onBattery = H.stopOnBattery && low; low &= CfgInt(L"bateria", 1) == 2; if (low != H.thrift) { H.thrift = low; if (H.player) PostMessageW(H.player, WMA_TUNE, 0, 0); } }      // bateria: 1 para, 2 sigue a menos imágenes por segundo
static void PlanNext() {      // cambio automático de fondo; cuenta también el tiempo con el PC apagado
    KillTimer(H.wnd, T_NEXT); int every = CfgInt(L"rotar", 0); if (every <= 0) return;
    LONGLONG left = _wtoi64(CfgGet(L"rotado", L"0").c_str()) + every - (LONGLONG)Minutes();
    SetCoalescableTimer(H.wnd, T_NEXT, UINT(std::clamp<LONGLONG>(left, 1, every) * 60000), nullptr, 20000);
}
static void PlanDay() {      // un fondo de día y otro de noche: solo se cambia al pasar la hora, para respetar lo que se elija a mano
    KillTimer(H.wnd, T_DAY); if (!CfgInt(L"horario", 0)) return;
    SYSTEMTIME t; GetLocalTime(&t); int now = t.wHour * 60 + t.wMinute, d = CfgInt(L"dia", 480), n = CfgInt(L"noche", 1200); bool theme = CfgInt(L"horario", 0) == 2, day = theme ? !DarkMode() : d <= n ? now >= d && now < n : now >= d || now < n; auto want = CfgGet(day ? L"fondo_dia" : L"fondo_noche", L"");
    if (CfgGet(L"turno", L"") != (day ? L"d" : L"n")) {
        CfgSet(L"turno", day ? L"d" : L"n"); if (want.rfind(L"lista:", 0) == 0) { CfgSet(L"lista", want.substr(6)); if (HANDLE h = Launch(L"--siguiente")) CloseHandle(h); } else if (!want.empty() && want != CfgGet(L"actual", L"")) { CfgSet(L"actual", want); if (Layout() == LAY_EACH) for (auto& m : H.mons) CfgSet((L"pantalla_" + m.key).c_str(), want); if (HANDLE h = Launch(L"--aplicar")) CloseHandle(h); }
    }
    if (theme) return;      // avisa Windows al cambiar de tema
    int left = ((day ? n : d) - now + 1440) % 1440; SetCoalescableTimer(H.wnd, T_DAY, UINT(std::clamp(left * 60 - t.wSecond + 1, 5, 3600) * 1000), nullptr, 2000);
}
static void Keys() {
    for (int k : {K_PAUSE, K_NEXT, K_PANEL, K_BACK}) UnregisterHotKey(H.wnd, k); if (!CfgInt(L"atajos", 0)) return;
    RegisterHotKey(H.wnd, K_PAUSE, MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'P'); RegisterHotKey(H.wnd, K_NEXT, MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'N'); RegisterHotKey(H.wnd, K_PANEL, MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'O'); RegisterHotKey(H.wnd, K_BACK, MOD_WIN | MOD_ALT | MOD_NOREPEAT, 'B');
}
// Si el vídeo que se acaba de poner pesa de más para esta pantalla, se aligera una vez, de fondo.
static void Lighten() { for (auto& m : H.mons) if (auto id = WallpaperFor(m); id.rfind(L"video:", 0) == 0 && !CfgIn(L"pendiente", id.substr(6)).empty()) { if (HANDLE h = Launch(L"--optimizar")) CloseHandle(h); return; } }
static void Reload() {
    H.mons = Monitors(); H.animated = 0; for (size_t i = 0; i < H.mons.size(); i++) if (NeedsPlayer(WallpaperFor(H.mons[i])) && !OptionsOf(H.mons[i]).still) H.animated |= 1 << i;
    H.saver = CfgInt(L"ahorro", 0) != 0; H.stopOnBattery = CfgInt(L"bateria", 1) == 1; H.stopOnGame = CfgInt(L"juego", 1) != 0; Battery(); PlanNext(); H.rules.clear(); H.quiets.clear(); for (auto& k : CfgKeys(L"parar")) (CfgIn(L"parar", k) == L"2" ? H.quiets : H.rules).push_back(k); H.awayAfter = UINT(std::clamp(CfgInt(L"ausente", 0), 0, 600)) * 60000; if (!H.awayAfter) { H.away = false; KillTimer(H.wnd, T_AWAY); } H.ruleWnd = nullptr; Keys(); PlanDay();
    H.failed = false; H.failures = H.stalls = 0; H.falls[0] = H.falls[1] = 0;
    if (int card = CfgInt(L"grafica", 0); std::exchange(H.card, card) != card) { StopPlayer(); H.visible = false; }      // otra gráfica: hay que empezar de nuevo
    // Con el reproductor ya abierto se le pide que cambie él mismo: la gráfica está lista y el cambio es inmediato.
    if (DWORD_PTR done = 0; H.player && H.animated && SendMessageTimeoutW(H.player, WMA_SWAP, 0, 0, SMTO_ABORTIFHUNG, 500, &done) && done) { Evaluate(); if (H.calm) Lighten(); return; }
    if (H.visible && H.player && H.animated) {
        // El fondo actual sigue debajo hasta que el nuevo tiene su primera imagen: nunca asoma otro.
        DropOld(); H.oldProc = H.proc; H.oldPlayer = H.player; H.proc = nullptr; H.player = nullptr;
    } else StopPlayer();
    H.visible = false;
    Evaluate();
}

static void OpenPanel(bool update = false) {      // varios clics seguidos son el mismo: mientras la ventana está naciendo no se pide otra
    if (Tracing()) Log(L"clic: ventana %d, proceso %d, %d ms", OpenWindow_(PANEL_CLASS) != nullptr, H.panel && WaitForSingleObject(H.panel, 0) == WAIT_TIMEOUT, int(GetTickCount64() - H.asked));
    if (update) { if (HANDLE h = Spawn(L"--panel actualizar", NORMAL_PRIORITY_CLASS, nullptr)) { AllowSetForegroundWindow(GetProcessId(h)); CloseHandle(h); } return; }      // si ya hay una abierta, se lo pasa
    if (HWND w = OpenWindow_(PANEL_CLASS)) { DWORD pid; GetWindowThreadProcessId(w, &pid); AllowSetForegroundWindow(pid); if (IsIconic(w)) ShowWindowAsync(w, SW_RESTORE); SetForegroundWindow(w); return; }
    if (H.panel) { HANDLE one = OpenMutexW(SYNCHRONIZE, FALSE, (std::wstring(L"Local\\") + PANEL_CLASS).c_str()); if (one) CloseHandle(one); auto age = GetTickCount64() - H.asked; if (WaitForSingleObject(H.panel, 0) == WAIT_TIMEOUT && (age < 700 || (one && age < 5000))) return; CloseHandle(H.panel); H.panel = nullptr; }
    H.asked = GetTickCount64(); H.panel = Spawn(L"--panel", NORMAL_PRIORITY_CLASS, nullptr); if (H.panel) AllowSetForegroundWindow(GetProcessId(H.panel));
}

static void Put(const std::wstring& id) {      // un favorito, desde el icono
    Remember(CfgGet(L"actual", L"")); CfgSet(L"actual", id); if (Layout() == LAY_EACH) for (auto& m : H.mons) CfgSet((L"pantalla_" + m.key).c_str(), id); CfgSet(L"rotado", std::to_wstring(Minutes())); if (HANDLE h = Launch(L"--aplicar", NORMAL_PRIORITY_CLASS)) CloseHandle(h);
}
static void Menu() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, 0, M_PANEL, Tr(L"Abrir " APP_NAME, L"Open " APP_NAME));
    if (auto v = CfgGet(L"nueva", L""); Newer(v)) AppendMenuW(m, 0, M_NEWS, (Tr(L"Versión nueva: ", L"New version: ") + v).c_str());
    AppendMenuW(m, 0, M_NEXT, Tr(L"Siguiente fondo", L"Next wallpaper"));
    if (!CfgGet(L"atras", L"").empty()) AppendMenuW(m, 0, M_BACK, Tr(L"Fondo anterior", L"Previous wallpaper"));
    std::vector<std::wstring> favs = CfgKeys(L"favoritos"); if (favs.size() > 20) favs.resize(20);
    if (!favs.empty()) { HMENU f = CreatePopupMenu(); auto now = CfgGet(L"actual", L""); for (size_t i = 0; i < favs.size(); i++) { std::wstring t; for (auto c : TitleOf(favs[i]).substr(0, 50)) t += c == L'&' ? L"&&" : std::wstring(1, c); AppendMenuW(f, favs[i] == now ? MF_CHECKED : 0, M_FAV + i, t.c_str()); } AppendMenuW(m, MF_POPUP, (UINT_PTR)f, Tr(L"Favoritos", L"Favourites")); }
    AppendMenuW(m, SoundOn() ? MF_CHECKED : 0, M_SOUND, Tr(L"Sonido del fondo", L"Wallpaper sound"));
    AppendMenuW(m, H.manual ? MF_CHECKED : 0, M_PAUSE, Tr(L"Pausar fondo", L"Pause wallpaper"));
    if (!H.manual) AppendMenuW(m, 0, M_HOUR, Tr(L"Pausar durante una hora", L"Pause for an hour"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, 0, M_QUIT, Tr(L"Salir", L"Quit"));
    SetMenuDefaultItem(m, M_PANEL, FALSE);
    POINT p; GetCursorPos(&p); SetForegroundWindow(H.wnd);
    UINT k = TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, p.x, p.y, 0, H.wnd, nullptr); PostMessageW(H.wnd, WM_NULL, 0, 0); DestroyMenu(m);
    if (k >= M_FAV && k - M_FAV < favs.size()) Put(favs[k - M_FAV]); else if (k) SendMessageW(H.wnd, WM_COMMAND, k, 0); TrimSoon();
}

static void Another() { if (CfgInt(L"rotar_inicio", 0)) if (HANDLE h = Launch(L"--siguiente")) CloseHandle(h); }      // uno distinto al encender y al volver de la suspensión
static void Retry() { H.stalls = 0; H.falls[0] = H.falls[1] = 0; if (!H.failed) return; H.failed = false; H.failures = 0; Evaluate(); }      // un fallo pasajero de la gráfica no deja el fondo parado para siempre
static void GiveUp() {      // gráfica o archivo con problemas: se queda la imagen fija
    H.failed = true; KillTimer(H.wnd, T_POLL);
    Tray(NIM_MODIFY, Tr(L"El fondo ha fallado varias veces y se ha detenido. Queda la imagen fija.", L"The wallpaper failed several times and was stopped. The still image stays."));
}
// Uno que no llega a enseñar su primera imagen: a cada intento seguido se le da más tiempo, y al tercero se deja. Recién encendido el PC va lento y no cuenta.
static const ULONGLONG kPatience[] = {90000, 180000, 300000};
static bool Stalled() { if (SignedIn() < 180 || ++H.stalls < (int)std::size(kPatience)) return false; H.stalls = 0; GiveUp(); return true; }
static LRESULT CALLBACK HostProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == H.taskbarMsg && m) {          // el Explorador se ha reiniciado
        H.shellAt = GetTickCount64(); Tray(NIM_ADD); if (H.player && !IsWindow(H.player)) { StopPlayer(); H.visible = false; } SetTimer(w, T_CHECK, 1500, nullptr); return 0;      // Windows avisa de esto también al crear la barra y al cambiar la escala: si el fondo sigue vivo, no se toca
    }
    switch (m) {
    case WMA_TRAY:
        if (LOWORD(lp) == WM_LBUTTONUP) OpenPanel();
        else if (LOWORD(lp) == NIN_BALLOONUSERCLICK) OpenPanel(std::exchange(H.news, false)); else if (LOWORD(lp) == NIN_BALLOONTIMEOUT) H.news = false;
        else if (LOWORD(lp) == WM_RBUTTONUP) Menu();
        else if (LOWORD(lp) == WM_MBUTTONUP) SendMessageW(w, WMA_TOGGLE, 0, 0);      // la rueda, sobre el icono: pausa
        else if (LOWORD(lp) == WM_MOUSEMOVE) { static ULONGLONG told = 0; if (auto t = GetTickCount64(); t - told > 2000) { told = t; Tray(NIM_MODIFY); } }      // al acercarse, que el rótulo esté al día
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == M_PANEL || LOWORD(wp) == M_NEWS) OpenPanel();
        if (LOWORD(wp) == M_PAUSE) SendMessageW(w, WMA_TOGGLE, 0, 0);
        if (LOWORD(wp) == M_BACK) if (HANDLE h = Launch(L"--anterior", NORMAL_PRIORITY_CLASS)) CloseHandle(h);
        if (LOWORD(wp) == M_HOUR) { if (!H.manual) SendMessageW(w, WMA_TOGGLE, 0, 0); CfgSet(L"pausa", L"0"); SetCoalescableTimer(w, T_HOUR, 3600000, nullptr, 10000); }
        if (LOWORD(wp) == M_NEXT) if (HANDLE h = Launch(L"--siguiente", NORMAL_PRIORITY_CLASS)) CloseHandle(h);
        if (LOWORD(wp) == M_SOUND) { PutSound(!SoundOn()); if (H.player) PostMessageW(H.player, WMA_TUNE, 0, 0); if (HWND p = FindWindowW(PANEL_CLASS, nullptr)) PostMessageW(p, WM_SETTINGCHANGE, 0, 0); }
        if (LOWORD(wp) == M_QUIT) DestroyWindow(w);
        return 0;
    case WMA_TOGGLE: KillTimer(w, T_HOUR); H.manual = !H.manual; CfgSet(L"pausa", H.manual ? L"1" : L"0"); Tray(NIM_MODIFY); Evaluate(); return 0;
    case WMA_RELOAD: Reload(); TrimSoon(); return 0;
    case WMA_HEAVY: Lighten(); return 0;
    case WMA_TUNE: if (H.player) PostMessageW(H.player, WMA_TUNE, 0, 0); return 0;
    case WM_HOTKEY: if (wp == K_PAUSE) SendMessageW(w, WMA_TOGGLE, 0, 0); else if (wp == K_PANEL) OpenPanel(); else if (HANDLE h = Launch(wp == K_BACK ? L"--anterior" : L"--siguiente", NORMAL_PRIORITY_CLASS)) CloseHandle(h); return 0;
    case WM_TIMECHANGE: PlanDay(); return 0;
    case WMA_STATUS: { if (wp != 2) return wp == 1 ? (LRESULT)H.startMs : State(); DWORD_PTR s = 0; static LRESULT known = 5; if (!SoundOn()) return 0; if (!H.player) return H.animated ? 5 : 1; if (SendMessageTimeoutW(H.player, WMA_FRAMES, 3, 0, SMTO_ABORTIFHUNG, 150, &s)) known = (LRESULT)s; return known; }      // si no contesta a tiempo se repite lo último que se supo
    case WMA_READY:
        if (DWORD pid = 0; !H.proc || !GetWindowThreadProcessId((HWND)wp, &pid) || pid != GetProcessId(H.proc)) return 0;      // un aviso atrasado de uno que ya se ha cerrado
        SetTimer(w, T_OLD, 700, nullptr);      // el anterior se queda debajo mientras el nuevo termina de aparecer
        H.player = (HWND)wp; H.starting = false; H.stalls = 0; H.startMs = GetTickCount64() - H.started; if (!H.calm) { H.calm = true; if (double s = SignedIn(); s < 600) Log(L"Al encender: programa abierto a los %.1f s de iniciar sesión y fondo en pantalla a los %.1f s", s - (GetTickCount64() - H.born) / 1000., s), Another(); LowImpact(); SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS); }      // sin gastar, pero que el clic en el icono responda enseguida
        PostMessageW(H.player, WMA_PAUSE, H.sent = H.visible ? ~H.seen : -1, 0); PostMessageW(H.player, WMA_TUNE, H.hush ? 1 : 2, 1);      // por si los ajustes o la barra de tareas han cambiado mientras nacía
        TrimSoon(); return 0;
    case WMA_NEWS: H.news = true; Tray(NIM_MODIFY, (Tr(L"Hay una versión nueva, la ", L"There is a new version, ") + CfgGet(L"nueva", L"") + Tr(L". Pulsa aquí para actualizar.", L". Click here to update.")).c_str()); return 0;
    case WM_TIMER:
        if (wp == T_CHECK) {
            if (++H.burst < (int)std::size(kBurst)) SetTimer(w, T_CHECK, kBurst[H.burst], nullptr); else KillTimer(w, T_CHECK);
            Evaluate();
        } else if (wp == T_POLL) { if (H.starting && H.proc && GetTickCount64() - H.started > kPatience[H.stalls]) { Log(L"El reproductor no arranca en %llu s", kPatience[H.stalls] / 1000); StopPlayer(); H.visible = false; Stalled(); } Evaluate(); }
        else if (wp == T_HOUR) { KillTimer(w, T_HOUR); if (H.manual) SendMessageW(w, WMA_TOGGLE, 0, 0); }
        else if (wp == T_FRONT) { if (!(Foreground() == g_front)) Soon(); }
        else if (wp == T_SLEEP) { StopPlayer(); TrimSoon(); }
        else if (wp == T_OLD) { KillTimer(w, T_OLD); DropOld(); }
        else if (wp == T_NEXT) { KillTimer(w, T_NEXT); if (H.locked || H.displayOff || HasGame()) SetTimer(w, T_NEXT, 60000, nullptr); else if (LONGLONG(Minutes()) - _wtoi64(CfgGet(L"rotado", L"0").c_str()) >= CfgInt(L"rotar", 0)) { if (HANDLE h = Launch(L"--siguiente")) CloseHandle(h); SetTimer(w, T_NEXT, 60000, nullptr); } else PlanNext(); }
        else if (wp == T_DAY) PlanDay();
        else if (wp == T_TRAY) Tray(NIM_ADD);
        else if (wp == T_NEWS) { News(); TrimSoon(); }
        else if (wp == T_AWAY) { if (Idle() < 2000) Evaluate(); }
        else if (wp == T_LATER) {      // lo que no corre prisa, cuando el PC ya ha terminado de encenderse
            KillTimer(w, T_LATER); if (!H.calm) { H.calm = true; if (SignedIn() < 600) Another(); LowImpact(); SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS); } FixPaths(); DropOld_(); if (StaleAutostart()) if (HANDLE h = Launch(L"--arranque")) CloseHandle(h);
            Lighten(); News(); SetCoalescableTimer(w, T_NEWS, 3600000, nullptr, 60000); TrimSoon();
        }
        else if (wp == T_SCREENS) { if (H.stopOnGame && HasGame()) { SetTimer(w, T_SCREENS, 3000, nullptr); return 0; }      // un juego ha cambiado la resolución: al salir volverá
            KillTimer(w, T_SCREENS); if (HANDLE h = Launch(L"--aplicar")) CloseHandle(h); TrimSoon(); }
        else if (wp == T_TRIM) { KillTimer(w, T_TRIM); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
        return 0;
    case WM_WTSSESSION_CHANGE:
        if (wp == WTS_SESSION_LOCK || wp == WTS_CONSOLE_DISCONNECT || wp == WTS_REMOTE_DISCONNECT) H.locked = true;
        if (wp == WTS_SESSION_UNLOCK || wp == WTS_CONSOLE_CONNECT || wp == WTS_REMOTE_CONNECT) H.locked = false;
        if (!H.locked) { PlanDay(); Retry(); }
        Soon(); return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMRESUMEAUTOMATIC) { Retry(); PlanNext(); PlanDay(); Another(); }
        if (wp == PBT_POWERSETTINGCHANGE && lp) {
            auto s = (POWERBROADCAST_SETTING*)lp;
            if (s->PowerSetting == kDisplayState) { H.displayOff = s->Data[0] == 0; Soon(); }
            if (s->PowerSetting == kPower || s->PowerSetting == kSaver) { bool was = H.onBattery; Battery(); if (was != H.onBattery) Soon(); }
        }
        return TRUE;
    // Se conecta, se quita o cambia una pantalla: se vuelve a repartir todo solo. Otros avisos sin cambios reales se ignoran.
    case WM_DISPLAYCHANGE: { auto now = Monitors(); bool same = now.size() == H.mons.size(); for (size_t i = 0; same && i < now.size(); i++) same = now[i].key == H.mons[i].key && EqualRect(&now[i].rc, &H.mons[i].rc) && now[i].hz == H.mons[i].hz;
        if (same) return 0; Log(L"Han cambiado las pantallas"); StopPlayer(); H.visible = false; H.mons = now; H.animated = 0; SetTimer(w, T_SCREENS, 800, nullptr); return 0; }
    case WM_SETTINGCHANGE: if (lp && CfgInt(L"horario", 0) == 2 && !wcscmp((const wchar_t*)lp, L"ImmersiveColorSet")) PlanDay(); if (wp == SPI_SETWORKAREA) { auto now = Monitors(); bool moved = false; if (now.size() == H.mons.size()) for (size_t i = 0; i < now.size(); i++) { moved |= now[i].work.bottom != H.mons[i].work.bottom; H.mons[i].work = now[i].work; } if (moved && H.player) PostMessageW(H.player, WMA_TUNE, 0, 1); } break;      // las barras de música se apoyan en la barra de tareas
    case WM_CLOSE: DestroyWindow(w); return 0;
    case WM_ENDSESSION: if (wp) StopPlayer(); return 0;
    case WM_DESTROY:
        if (HWND p = FindWindowW(PANEL_CLASS, nullptr)) PostMessageW(p, WM_CLOSE, 0, 0);
        StopPlayer(); Tray(NIM_DELETE); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

static void OnPlayerExit() {
    DWORD code = 0; GetExitCodeProcess(H.proc, &code); bool never = H.starting;
    CloseHandle(H.proc); H.proc = nullptr; H.player = nullptr; H.starting = false; H.visible = false;
    if (GetTickCount64() - H.started > 60000) H.failures = 0;
    Log(L"El reproductor se cerró solo (código %lu)", code); if (code == EXIT_CARD) { SetTimer(H.wnd, T_CHECK, 1500, nullptr); return; }      // ha cambiado de gráfica: no es un fallo
    if (never && code && code != 4 && GetTickCount64() - H.started > 60000 && Stalled()) return;      // 4: aún no hay escritorio, y ese puede tardar lo que quiera
    if (H.failures == 2 && !(H.shellAt && GetTickCount64() - H.shellAt < 120000)) {      // quizá la gráfica no puede con ese vídeo: se convierte a un formato que entienden todas. Si el que se está cayendo es el Explorador, que se lleva al reproductor por delante, el vídeo no tiene la culpa
        bool any = false; for (auto& m : H.mons) if (auto id = WallpaperFor(m); id.rfind(L"video:", 0) == 0 && CfgIn(L"intentados", id.substr(6)).empty() && !VideoPath(id.substr(6)).empty() && VideoPath(id.substr(6)).find(L".ligero.") == std::wstring::npos) { CfgPut(L"pendiente", id.substr(6), L"1"); any = true; }
        if (any) if (HANDLE h = Launch(L"--optimizar")) CloseHandle(h);
    }
    if (SignedIn() < 180) H.failures = std::min(H.failures, 1);      // recién encendido la gráfica puede no estar lista: se insiste
    auto t = GetTickCount64(); bool again = H.falls[1] && t - H.falls[1] < 30 * 60000; if (SignedIn() >= 180 && !(H.shellAt && t - H.shellAt < 120000)) { H.falls[1] = H.falls[0]; H.falls[0] = t; } else again = false;      // uno que aguanta unos minutos y se cae, una y otra vez, tampoco vale: a la tercera en media hora se deja
    if (++H.failures >= 3 || again) GiveUp(); else SetTimer(H.wnd, T_CHECK, 1500, nullptr);
}

int RunHost(HINSTANCE hi) {
    CreateMutexW(nullptr, TRUE, Trial() ? L"Local\\LightWallpapersPrueba" : L"Local\\LightWallpapers");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    H.hi = hi; H.manual = CfgInt(L"pausa", 0) != 0;      // si se dejó en pausa, sigue en pausa al volver a encender
    H.job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_PROCESS_MEMORY; li.ProcessMemoryLimit = SIZE_T(3) << 30;      // un fondo dañado o malintencionado no puede comerse la memoria del PC
    SetInformationJobObject(H.job, JobObjectExtendedLimitInformation, &li, sizeof li);

    WNDCLASSW wc{}; wc.lpfnWndProc = HostProc; wc.hInstance = hi; wc.lpszClassName = HOST_CLASS;
    RegisterClassW(&wc);
    H.taskbarMsg = RegisterWindowMessageW(L"TaskbarCreated");
    H.wnd = CreateWindowExW(WS_EX_TOOLWINDOW, HOST_CLASS, APP_NAME, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, hi, nullptr);
    Tray(NIM_ADD);
    { WTSINFOEXW* i = nullptr; DWORD n = 0; if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfoEx, (LPWSTR*)&i, &n) && i) { H.locked = i->Level == 1 && i->Data.WTSInfoExLevel1.SessionFlags == WTS_SESSIONSTATE_LOCK; WTSFreeMemory(i); } }      // quizá se ha arrancado ya bloqueado
    WTSRegisterSessionNotification(H.wnd, NOTIFY_FOR_THIS_SESSION);
    RegisterPowerSettingNotification(H.wnd, &kDisplayState, DEVICE_NOTIFY_WINDOW_HANDLE);
    // Solo avisos poco frecuentes; los de movimiento continuo gastarían procesador.
    for (auto e : {std::pair<DWORD, DWORD>{EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND},
                   {EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MOVESIZEEND},
                   {EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND},
                   {EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED}})
        SetWinEventHook(e.first, e.second, nullptr, OnWinEvent, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    RegisterPowerSettingNotification(H.wnd, &kPower, DEVICE_NOTIFY_WINDOW_HANDLE); RegisterPowerSettingNotification(H.wnd, &kSaver, DEVICE_NOTIFY_WINDOW_HANDLE);
    if (CfgGet(L"actual", L"").empty()) RememberOriginal();      // el primer día, antes de tocar nada
    Reload();
    if (!CfgGet(L"actual", L"").empty() && CfgGet(L"vistas", L"") != ScreensMark()) if (HANDLE h = Launch(L"--aplicar quieto")) CloseHandle(h);     // han cambiado las pantallas con el programa cerrado
    SetCoalescableTimer(H.wnd, T_LATER, 30000, nullptr, 5000); TrimSoon();

    for (;;) {
        DWORD n = H.proc ? 1 : 0;
        DWORD r = MsgWaitForMultipleObjects(n, &H.proc, FALSE, INFINITE, QS_ALLINPUT);
        if (n && r == WAIT_OBJECT_0) { OnPlayerExit(); continue; }
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return 0;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
    }
}

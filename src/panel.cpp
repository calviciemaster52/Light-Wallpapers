// Panel: elegir fondo y ajustar el escritorio. Es un proceso aparte: al cerrarlo no queda nada en memoria.
#include "common.h"
#include <thread>
#include <windowsx.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <d2d1_1.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <dwrite.h>
#include <wincodec.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj_core.h>
#include <propsys.h>
#include <uiautomationcore.h>
#include <uiautomationcoreapi.h>
#include <shobjidl_core.h>
#include <commdlg.h>
#pragma comment(lib, "comdlg32.lib")
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <unordered_map>
#include <utility>

struct Item { std::wstring id, title; Com<ID2D1Bitmap> thumb; bool tried = false, fav = false, big = false; };      // big: se enseña en grande y su miniatura lleva el doble de detalle
struct Hit { D2D1_RECT_F r; std::function<void()> act, alt; bool scrolls; std::function<void(float)> drag; float at = 0; std::function<void(int, float, float)> pad; const wchar_t* tip = nullptr; };      // pad: arrastrar en dos direcciones; 0 al pulsar, 1 al mover y 2 al soltar
struct Spoken { D2D1_RECT_F r; std::wstring name; int hit; };      // para el lector de pantalla; hit: -1, un texto suelto
struct MenuItem { const wchar_t* icon; std::wstring label; std::function<void()> act; };
enum { PAGE_HOME, PAGE_CREATE, PAGE_GALLERY, PAGE_EFFECTS, PAGE_SCREENS, PAGE_SETTINGS, PAGE_ABOUT, PAGE_STUDIO, PAGE_BRING, PAGE_SETUP };      // la última es el taller de Light Creator, que va en su propia ventana
struct Screen { Stage* s = nullptr; int gen = -1; Com<ID2D1Bitmap1> bmp; D2D1_RECT_F box{}, all{}, clip{}; float rad = 0, grow = 1; bool drawn = false, solid = false; };      // una imagen en vivo dentro de la ventana y cómo se colocó: all, donde cae entera; clip, lo que se ve
struct Beat { D2D1_RECT_F r; std::function<void()> draw; };      // un adorno que se mueve solo: se repinta con cada imagen, sin tocar el resto

static struct {
    HWND wnd; float dpi = 1, scroll = 0, maxScroll = 0, w = 0, h = 0, clipTop = 0, clipBottom = 0;
    Com<ID2D1Factory1> d2d; Com<ID3D11Device> dev; Com<ID3D11DeviceContext> gpu; Com<IDXGISwapChain1> swap; Com<ID2D1Device> d2dev; Com<ID2D1DeviceContext> rt; Com<ID2D1SolidColorBrush> br; Com<ID2D1LinearGradientBrush> grad; Com<ID2D1StrokeStyle> round, dash;
    Com<IDWriteFactory> dw; Com<IDWriteTextFormat> title, head, body, small_, mid, icon, iconS, wrap, huge, iconL, tiny; Com<IWICImagingFactory> wic;
    std::vector<Item> items; std::vector<Hit> hits; int hot = -1, focus = -1; bool keys = false, tracking = false, press = false, sizing = false, covered = false, ghost = false, still = false, slow = false, asleep = false, layered = false; ULONGLONG touched = 0, painted = 0; Com<ID2D1Bitmap> mist; std::wstring mistOf; std::unordered_map<ULONGLONG, Com<ID2D1LinearGradientBrush>> ramps; std::unordered_map<ULONGLONG, Com<ID2D1RadialGradientBrush>> halos; Com<ID2D1BitmapBrush1> stamp; double cost[4]{}; int part = 0; float tall = 400; ULONGLONG born = GetTickCount64(); int heard = 0, away = 0, notice = 0, other = 0, lost = 0, got = 0; bool looked = false, askedFf = false; std::vector<Found> found;      // notice: qué se ofrece en la portada (1 abrir con el PC, 2 traer fondos, 3 versión nueva)
    bool rough = false; Com<ID3D11Texture2D> paper, copy; Com<ID2D1Bitmap1> layer; Com<ID2D1Multithread> mt; std::vector<Beat> beats;
    bool creator = false, drawer = false, active = true; int page = PAGE_HOME, frameHot = 0; std::wstring naming; std::map<std::wstring, float> anim; std::map<std::wstring, Screen> live; std::wstring over; ULONGLONG overAt = 0; bool moving = false, motion = true; ULONGLONG tick = 0; float pace = 1; int paints = 0; double spent = 0, worst = 0;
    std::wstring current, message; ULONGLONG messageAt = 0; int progress = -1, step = 0; ULONGLONG since = 0; int state = -1;
    struct Task* busy = nullptr; std::vector<struct Task*> queue; std::atomic<int> working = 0;
    std::vector<Monitor> mons; std::vector<std::wstring> on; int target = 0; std::vector<std::wstring> names; bool later = false, under = false;      // pantallas, qué fondo tiene cada una y cuál se está eligiendo
    std::vector<MenuItem> menu; D2D1_POINT_2F menuAt{}, mouse{}, at{}, down{}; std::wstring last; D2D1_RECT_F menuIn{}; std::function<void(int, float, float)> pad;      // menuIn: zona donde tiene que caber el menú
    std::wstring edit, text, reveal; size_t caret = 0; bool all = false, inBox = false;          // cambio de nombre
    std::wstring tuning; int tuned = -1; std::vector<Spoken> told; std::vector<std::wstring> chosen, listed; std::wstring pivot;      // chosen: los elegidos para hacer algo con todos a la vez; listed: los que se ven, en orden; pivot: el último que se marcó
    std::map<std::wstring, std::wstring> field; int show = 0; std::function<void(float)> drag; D2D1_RECT_F dragBox{};      // cuadros de texto, filtro de la biblioteca y deslizador en marcha
    // Galería
    std::vector<Shared> shop; std::map<std::wstring, Com<ID2D1Bitmap>> pics; std::wstring newer, share, pick; std::vector<std::wstring> mine; int shopState = 0, news = 0, tag = 0, sort = 0, sift = 0, giveTag = 0, giveLicense = 0; bool owner = false, giveSound = false, giveMine = false;
} P;

// Medidas del diseño, en puntos independientes de la escala de Windows.
static const float kNav = 0, kSide = 330, kTop = 70, kBar = 46, kPad = 40;      // kTop: dónde empieza cada página, bajo la navegación; kBar: lo mismo en Light Creator
#include "temas.h"
static void SaveField(); static void Edited(); static void Thumbs(const Shared& s);
static bool Aside() { return Trial() && !GetEnvironmentVariableW(L"FONDO_VISIBLE", nullptr, 0); }      // las pruebas van fuera de la pantalla para no molestar
static HWND Host() { return FindWindowW(HOST_CLASS, nullptr); }
static void Repaint() { if (P.wnd) InvalidateRect(P.wnd, nullptr, FALSE); }
static void Announce(const std::wstring& s);
static void Say(const std::wstring& s) { Announce(s); P.message = s; P.messageAt = GetTickCount64(); Repaint(); }

static void Go(const std::wstring& what) { if (Trial()) Log(L"abriría %s", what.c_str()); else if (what[0] == L'/') ShellExecuteW(P.wnd, nullptr, L"explorer.exe", what.c_str(), nullptr, SW_SHOW); else ShellExecuteW(P.wnd, L"open", what.c_str(), nullptr, nullptr, SW_SHOW); }      // una página, o «/select,» para señalar un archivo en su carpeta

static bool Many() { return P.mons.size() > 1; }
static bool Each() { return Many() && Layout() == LAY_EACH; }
static std::wstring ScreenKey(const Monitor& m) { return L"pantalla_" + m.key; }
static void Sync() {      // qué hay puesto ahora mismo en cada pantalla
    P.current = CfgGet(L"actual", L""); P.on.clear(); for (auto& m : P.mons) P.on.push_back(WallpaperFor(m));
    P.target = std::clamp(P.target, 0, std::max(0, (int)P.mons.size() - 1)); if (Lit.from != P.current) { Lit.from = P.current; Theme(); }
}
// Cuándo llegó cada uno, por su archivo más nuevo: el vídeo puede ser un enlace al original, con la fecha de aquel; su miniatura no.
static std::unordered_map<std::wstring, ULONGLONG> Ages() {
    std::unordered_map<std::wstring, ULONGLONG> r; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((LibraryDir() + L"*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return r;
    do { std::wstring s = f.cFileName; if (s[0] == L'_' || s[0] == L'.') continue; CharLowerBuffW(s.data(), (DWORD)s.size()); s = s.substr(0, s.find_last_of(L'.')); if (s.size() > 7 && !s.compare(s.size() - 7, 7, L".ligero")) continue; auto& t = r[s]; t = std::max(t, ULONGLONG(f.ftCreationTime.dwHighDateTime) << 32 | f.ftCreationTime.dwLowDateTime); } while (FindNextFileW(h, &f)); FindClose(h); return r;
}
static void Refresh() {
    auto old = std::move(P.items); P.items.clear(); auto todo = CfgKeys(L"pendiente");
    auto favs = CfgAll(L"favoritos"); auto low = [](std::wstring s) { CharLowerBuffW(s.data(), (DWORD)s.size()); return s; }; std::unordered_map<std::wstring, Item*> had; for (auto& o : old) had[o.id] = &o;
    for (auto& l : Library()) {
        Item i; i.id = l.id; i.title = l.title; i.fav = favs.count(low(l.id)) > 0; if (auto o = had.find(i.id); o != had.end()) { i.thumb = std::move(o->second->thumb); i.tried = o->second->tried; i.big = o->second->big; }
        P.items.push_back(std::move(i));
    }
    auto rank = [](const Item& i) { return i.id == L"original" ? 2 : i.id.rfind(L"escena:", 0) == 0 ? 1 : 0; }; std::stable_sort(P.items.begin(), P.items.end(), [&](auto& a, auto& b) { return rank(a) < rank(b); });      // lo tuyo, lo primero
    auto end = std::find_if(P.items.begin(), P.items.end(), [&](auto& i) { return rank(i) > 0; }); int how = CfgInt(L"orden", 0); auto name = [](const Item& a, const Item& b) { return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS, a.title.c_str(), -1, b.title.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN; };
    std::stable_sort(P.items.begin(), end, name); if (how == 1) { auto ages = Ages(); std::unordered_map<std::wstring, ULONGLONG> at; for (auto i = P.items.begin(); i != end; ++i) { auto n = low(i->id.substr(i->id.find(L':') + 1)); if (IsPicture(i->id)) n = n.substr(0, n.find_last_of(L'.')); at[i->id] = ages[n]; } std::stable_sort(P.items.begin(), end, [&](auto& a, auto& b) { return at[a.id] > at[b.id]; }); } else if (how == 2) std::stable_partition(P.items.begin(), end, [](auto& i) { return i.fav; });
    Sync(); P.tuning.clear(); for (auto& t : todo) if (std::find(P.on.begin(), P.on.end(), L"video:" + t) != P.on.end()) P.tuning = L"video:" + t;
}

// Los últimos que se han puesto, para volver a ellos con un clic desde la portada.
static std::vector<std::wstring> Recent() { std::vector<std::wstring> v; auto t = CfgGet(L"recientes", L""); for (size_t i = 0; i < t.size();) { auto e = std::min(t.find(L'|', i), t.size()); if (e > i) v.push_back(t.substr(i, e - i)); i = e + 1; } return v; }
static void Recall(const std::wstring& id) { auto v = Recent(); if (!P.current.empty() && (v.empty() || v[0] != P.current)) { v.erase(std::remove(v.begin(), v.end(), P.current), v.end()); v.insert(v.begin(), P.current); } v.erase(std::remove(v.begin(), v.end(), id), v.end()); v.insert(v.begin(), id); if (v.size() > 9) v.resize(9); std::wstring t; for (auto& i : v) t += i + L"|"; CfgSet(L"recientes", t); }

// Con todo animado se avisa directamente al vigilante y el cambio es inmediato; la imagen fija de Windows, que va debajo y no se ve,
// se pone después, cuando se deja de cambiar. Con imágenes fijas de por medio lo hace todo otro proceso.
static HANDLE Switch() {
    bool all = Host() && !P.mons.empty() && !P.mons[0].device.empty(); for (auto& m : P.mons) all &= NeedsPlayer(WallpaperFor(m)) && !OptionsOf(m).still; if (!all) return Launch(L"--aplicar");
    CfgSet(L"vistas", L""); PostMessageW(Host(), WMA_RELOAD, 0, 0); P.under = true; SetTimer(P.wnd, 6, 2000, nullptr); return nullptr;
}
// Pone un fondo. El trabajo lo hace otro proceso, así que el panel nunca espera. screen: -1 todas, -2 la que toque.
static HANDLE Apply(const std::wstring& id, int screen = -2) {
    if (screen == -1 && Each()) CfgSet(L"pantallas", L"0");
    if (screen >= 0 && !Each()) CfgSet(L"pantallas", L"1");
    if (screen == -2 && Layout() == LAY_EACH && !P.mons.empty()) screen = P.target;
    if (screen >= 0) {      // cada pantalla queda con el suyo apuntado
        for (auto& m : P.mons) if (CfgGet(ScreenKey(m).c_str(), L"").empty()) CfgSet(ScreenKey(m).c_str(), P.current);
        CfgSet(ScreenKey(P.mons[screen]).c_str(), id); P.target = screen; if (P.mons[screen].primary) CfgSet(L"actual", id);
    } else { if (id != P.current) Remember(P.current); CfgSet(L"actual", id); }
    CfgSet(L"rotado", std::to_wstring(Minutes())); Recall(id); Sync(); Repaint(); return Switch();
}
static void Use(const std::wstring& id, int screen = -2) { if (HANDLE h = Apply(id, screen)) CloseHandle(h); }
static void SetLayout(int k) {
    if (k == LAY_EACH) for (auto& m : P.mons) if (CfgGet(ScreenKey(m).c_str(), L"").empty()) CfgSet(ScreenKey(m).c_str(), P.current);
    CfgSet(L"pantallas", std::to_wstring(k)); Sync(); if (HANDLE h = Switch()) CloseHandle(h);
}

static void Forgotten(const std::wstring& id);      // sus retoques tampoco quedan en memoria
static void Remove(std::vector<std::wstring> ids) {
    ids.erase(std::remove_if(ids.begin(), ids.end(), [](auto& id) { return id.rfind(L"video:", 0) && !IsCreation(id) && !IsPicture(id); }), ids.end()); if (ids.empty()) { Say(Tr(L"Las escenas que trae el programa no se borran.", L"The scenes that come with the app can't be deleted.")); return; }
    auto what = ids.size() == 1 ? Tr(L"«", L"\"") + TitleOf(ids[0]) + Tr(L"»", L"\"") : std::to_wstring(ids.size()) + Tr(L" fondos", L" wallpapers");
    if (MessageBoxW(P.wnd, (Tr(L"¿Enviar ", L"Send ") + what + Tr(L" a la papelera?\nTus archivos originales no se tocan.", L" to the recycle bin?\nYour original files are not touched.")).c_str(), Tr(L"Quitar fondos", L"Remove wallpapers"), MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    auto bare = [](const std::wstring& id) { return id.substr(id.find(L':') + 1); }; auto gone = [&](const std::wstring& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }; bool used = false; for (auto& id : ids) { CfgPut(L"pendiente", bare(id), nullptr); DropFitted(bare(id)); }
    for (auto& k : CfgKeys(L"fondo")) { if ((k == L"actual" || k.rfind(L"pantalla_", 0) == 0) && gone(CfgGet(k.c_str(), L""))) { CfgSet(k.c_str(), L"escena:ondas"); used = true; } if ((k == L"fondo_dia" || k == L"fondo_noche") && gone(CfgGet(k.c_str(), L""))) CfgPut(L"fondo", k, nullptr); }
    if (used) { Sync(); if (HANDLE h = Switch()) { WaitForSingleObject(h, 8000); CloseHandle(h); } for (auto& id : ids) if (id[0] == L'v') for (int i = 0; i < 40; i++) { HANDLE f = CreateFileW(VideoPath(bare(id)).c_str(), DELETE, 0, nullptr, OPEN_EXISTING, 0, nullptr); if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); break; } if (GetLastError() != ERROR_SHARING_VIOLATION) break; Sleep(100); } }     // hay que soltarlo antes de borrarlo
    std::wstring from; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((LibraryDir() + L"*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) { do { std::wstring s = f.cFileName, stem = s.substr(0, s.find_last_of(L'.')); for (auto& id : ids) { auto n = bare(id); if (id[0] == L'v' ? _wcsicmp(s.c_str() + stem.size(), L".crea") && (!_wcsicmp(stem.c_str(), n.c_str()) || !_wcsicmp(stem.c_str(), (n + L".ligero").c_str())) : IsCreation(id) ? s == n + L".crea" || s == L"_p_" + n + L".jpg" : s == n) { from += LibraryDir() + s + L'\0'; break; } } } while (FindNextFileW(h, &f)); FindClose(h); }
    for (auto& id : ids) if (auto t = TouchPath(id); !from.empty() && Exists(t)) from += t + L'\0';
    if (!from.empty()) { SHFILEOPSTRUCTW op{P.wnd, FO_DELETE, from.c_str(), nullptr, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT}; SHFileOperationW(&op); }
    size_t all = ids.size(); ids.erase(std::remove_if(ids.begin(), ids.end(), [&](auto& id) { return id[0] == L'v' ? !VideoPath(bare(id)).empty() : Exists(IsCreation(id) ? CreationPath(bare(id)) : LibraryDir() + bare(id)); }), ids.end()); if (ids.size() < all) Say(Tr(L"Alguno sigue en uso y no se ha podido borrar. Prueba dentro de un momento.", L"Some are still in use and could not be deleted. Try again in a moment."));      // el que no se ha ido conserva su nombre y sus listas
    for (auto& id : ids) { for (auto sec : {L"nombres", L"favoritos", L"color", L"vida", L"autores"}) CfgPut(sec, id, nullptr); Forgotten(id); for (auto& n : CfgKeys(L"listas")) if (InList(n, id)) ListFlip(n, id); }
    for (auto& g : CfgKeys(L"galeria")) if (gone(CfgIn(L"galeria", g))) CfgPut(L"galeria", g, nullptr);
    P.chosen.clear(); Refresh(); Repaint();
}
static void Favorite(const std::wstring& id) { CfgPut(L"favoritos", id, CfgIn(L"favoritos", id).empty() ? L"1" : nullptr); Refresh(); }
// Varios a la vez: con el círculo de cada tarjeta, Ctrl o Mayús. Mientras haya alguno marcado, un clic marca en vez de poner.
static bool Chosen(const std::wstring& id) { return std::find(P.chosen.begin(), P.chosen.end(), id) != P.chosen.end(); }
static void Choose(const std::wstring& id) { if (id == L"original") return; if (auto i = std::find(P.chosen.begin(), P.chosen.end(), id); i != P.chosen.end()) P.chosen.erase(i); else P.chosen.push_back(id); P.pivot = id; Repaint(); }
static bool Choosing(const std::wstring& id) {      // verdadero si ese clic era para marcar
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0; if (!ctrl && !shift && P.chosen.empty()) return false; auto a = std::find(P.listed.begin(), P.listed.end(), P.pivot), b = std::find(P.listed.begin(), P.listed.end(), id);
    if (!shift || a == P.listed.end() || b == P.listed.end()) { Choose(id); return true; } if (b < a) std::swap(a, b); for (; a <= b; ++a) if (!Chosen(*a) && *a != L"original") P.chosen.push_back(*a); Repaint(); return true;
}
static void ChooseAll() { P.chosen = P.listed; P.chosen.erase(std::remove(P.chosen.begin(), P.chosen.end(), L"original"), P.chosen.end()); Repaint(); }

// El sonido, igual en todas partes: el botón, los ajustes y el icono leen lo mismo, y lo que se dice es lo que pasa de verdad en el reproductor.
static void SoundSoon() { if (P.wnd) SetTimer(P.wnd, 11, 250, nullptr); }
static bool AskSound() { DWORD_PTR v = SoundOn() ? 5 : 0; if (HWND h = Host()) SendMessageTimeoutW(h, WMA_STATUS, 2, 0, SMTO_ABORTIFHUNG, 250, &v); if (!SoundOn()) v = 0; bool news = P.heard != (int)v; P.heard = (int)v; return news; }
static const wchar_t* SoundSaid(int v) {
    switch (v) { case 0: return Tr(L"Apagado.", L"Off."); case 1: return Tr(L"Este fondo no lleva sonido.", L"This wallpaper has no sound."); case 2: return Tr(L"Callado: está sonando otra cosa.", L"Quiet: something else is playing."); case 3: return Tr(L"Callado mientras otra ventana tape el fondo.", L"Quiet while another window covers the wallpaper.");
        case 4: return Tr(L"Sonando ahora mismo.", L"Playing right now."); case 8: return Tr(L"Callado por el programa que estás usando.", L"Quiet because of the app you are using."); case 6: return Tr(L"Silenciado en el mezclador de volumen de Windows.", L"Muted in the Windows volume mixer."); case 7: return Tr(L"Windows no encuentra altavoces.", L"Windows finds no speakers."); default: return Tr(L"Volverá cuando el fondo se ponga en marcha.", L"It returns when the wallpaper starts moving."); }
}
static void Tell(UINT m) { if (HWND h = Host()) PostMessageW(h, m, 0, 0); }
// Sonido y ratón: se entera el fondo del escritorio y también la vista previa. Una imagen quieta solo necesita reproductor si lleva barras de música.
static void Tune(bool plan = false) { StageTune(); Tell(WMA_TUNE); if (plan) for (auto& id : P.on) if (IsPicture(id) && !IsAnimated(id)) { Tell(WMA_RELOAD); break; } Repaint(); }

// ---------- Ajustes de cada pantalla ----------
static void Later() { P.later = true; SetTimer(P.wnd, 3, 450, nullptr); Repaint(); }      // varios clics seguidos cuentan como un solo cambio
static void SetOpt(const wchar_t* k, int v, bool every = false) {
    for (int i = 0; i < (int)P.mons.size(); i++) if (every || i == P.target) CfgPut(L"fondo", k + P.mons[i].key, v ? std::to_wstring(v).c_str() : nullptr);
    Later();
}
static bool Synced() { return CfgInt(L"sincro", 1) != 0; }
static void FlipSync() {
    bool on = !Synced(), any = false; CfgSet(L"sincro", on ? L"1" : L"0"); for (auto& m : P.mons) any |= OptionsOf(m).delay > 0;
    if (!on && !any) for (size_t i = 1; i < P.mons.size(); i++) CfgSet((L"desfase_" + P.mons[i].key).c_str(), std::to_wstring(i * 20));     // para que se note desde el principio; luego se ajusta
    Later();
}
static void Shift(int by) {
    auto o = OptionsOf(P.mons[P.target]); if (Synced()) { CfgSet(L"sincro", L"0"); for (auto& m : P.mons) CfgPut(L"fondo", L"desfase_" + m.key, nullptr); o.delay = 0; }
    SetOpt(L"desfase_", std::clamp(int(o.delay * 10 + .5) + by, 0, 300));
}
static void Detect() { P.mons = Monitors(); P.names.clear(); for (auto& m : P.mons) P.names.push_back(ScreenName(m)); }
// Un número grande en cada pantalla durante un momento, para saber cuál es cuál.
static LRESULT CALLBACK NumberProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_TIMER) { DestroyWindow(w); return 0; }
    if (m != WM_PAINT) return DefWindowProcW(w, m, wp, lp);
    PAINTSTRUCT ps; HDC d = BeginPaint(w, &ps); RECT r; GetClientRect(w, &r); int h = r.bottom; HBRUSH b = CreateSolidBrush(RGB(0x23, 0x35, 0x86)); FillRect(d, &r, b); DeleteObject(b); SetBkMode(d, TRANSPARENT); SetTextColor(d, RGB(255, 255, 255));
    wchar_t t[8]; GetWindowTextW(w, t, 8); HFONT f = CreateFontW(-h * 6 / 10, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); auto o = SelectObject(d, f); DrawTextW(d, t, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(d, o); DeleteObject(f); EndPaint(w, &ps); return 0;
}
static void Identify() {
    WNDCLASSW wc{}; wc.lpfnWndProc = NumberProc; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"LightWallpapersNumero"; RegisterClassW(&wc);
    for (int i = 0; i < (int)P.mons.size(); i++) {
        auto& m = P.mons[i].rc; int s = std::min(m.right - m.left, m.bottom - m.top) / 4; HWND w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED, wc.lpszClassName, std::to_wstring(i + 1).c_str(), WS_POPUP, (m.left + m.right - s) / 2, (m.top + m.bottom - s) / 2, s, s, nullptr, nullptr, wc.hInstance, nullptr);
        SetLayeredWindowAttributes(w, 0, 235, LWA_ALPHA); DWM_WINDOW_CORNER_PREFERENCE c = DWMWCP_ROUND; DwmSetWindowAttribute(w, DWMWA_WINDOW_CORNER_PREFERENCE, &c, sizeof c); SetTimer(w, 1, 2500, nullptr); ShowWindow(w, SW_SHOWNOACTIVATE);
    }
}

// ---------- Cambio de nombre ----------
static void EndEdit(bool keep); static bool TypedNumber(const std::wstring& key, std::wstring t);
static void StartEdit(const std::wstring& id) { EndEdit(true); P.edit = id; P.text = TitleOf(id); P.caret = P.text.size(); P.all = true; Repaint(); }
static void StartField(const std::wstring& key) { if (P.edit == key) return; EndEdit(true); P.edit = key; P.text = P.field[key]; P.caret = P.text.size(); P.all = !P.text.empty(); Repaint(); }
static void SaveField() { if (!P.edit.empty() && P.edit[0] == L'#') { P.field[P.edit] = P.text; Edited(); } }      // se busca mientras se escribe
static void EndEdit(bool keep) {
    if (P.edit.empty()) return;
    if (P.edit[0] == L'#') { auto k = P.edit, t = P.text; bool find = k == L"#buscar" || k == L"#galeria" || k == L"#fx" || k == L"#anade" || k == L"#orden"; if (k == L"#lista" && !keep) P.naming.clear(); if (keep) SaveField(); else if (find) P.field[k].clear(); P.edit.clear(); if (keep) TypedNumber(k, t); Repaint(); return; }
    P.messageAt = 0;      // el aviso «escribe un nombre» ya no hace falta
    auto id = P.edit, t = P.text; P.edit.clear(); while (!t.empty() && t.back() == L' ') t.pop_back(); t.erase(0, t.find_first_not_of(L' ') == t.npos ? 0 : t.find_first_not_of(L' '));
    if (keep && t != TitleOf(id)) CfgPut(L"nombres", id, t.empty() ? nullptr : t.c_str());     // en blanco vuelve al nombre de siempre
    Refresh(); Repaint();
}
static void Insert(const std::wstring& s) {
    if (P.all) { P.text.clear(); P.caret = 0; P.all = false; }
    for (auto c : s) if (c >= 32 && c != 127 && P.text.size() < (P.edit == L"#texto" || P.edit == L"#encima" ? 300u : P.edit == L"#formula" ? 200u : 60u)) P.text.insert(P.caret++, 1, c);
    if (P.caret && IS_HIGH_SURROGATE(P.text[P.caret - 1]) && s.size() > 1) P.text.erase(--P.caret, 1);      // no cabía el emoji entero
    SaveField(); Repaint();
}
static bool ToClip(const std::wstring& s);
static bool EditKey(WPARAM k) {
    bool ctrl = GetKeyState(VK_CONTROL) < 0; auto& t = P.text; auto back = [&] { return P.caret > 1 && IS_LOW_SURROGATE(t[P.caret - 1]) && IS_HIGH_SURROGATE(t[P.caret - 2]) ? 2u : P.caret ? 1u : 0u; }; auto ahead = [&] { return P.caret + 1 < t.size() && IS_HIGH_SURROGATE(t[P.caret]) && IS_LOW_SURROGATE(t[P.caret + 1]) ? 2u : P.caret < t.size() ? 1u : 0u; };      // un emoji son dos letras que van juntas
    if (k == VK_RETURN || k == VK_TAB) EndEdit(true); else if (k == VK_ESCAPE) EndEdit(false);
    else if (k == VK_BACK || k == VK_DELETE) { if (P.all) { t.clear(); P.caret = 0; } else if (k == VK_BACK) { auto n = back(); P.caret -= n; t.erase(P.caret, n); } else t.erase(P.caret, ahead()); P.all = false; }
    else if (k == VK_HOME || k == VK_END || k == VK_LEFT || k == VK_RIGHT) { P.caret = k == VK_HOME || (P.all && k == VK_LEFT) ? 0 : k == VK_END || P.all ? t.size() : k == VK_LEFT ? P.caret - back() : P.caret + ahead(); P.all = false; }
    else if (ctrl && k == 'A') P.all = true;
    else if (ctrl && (k == 'C' || k == 'X')) { if (ToClip(t) && k == 'X') { t.clear(); P.caret = 0; P.all = false; } }
    else if (ctrl && k == 'V') { if (OpenClipboard(P.wnd)) { if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto s = (const wchar_t*)GlobalLock(h)) { Insert(s); GlobalUnlock(h); } CloseClipboard(); } }
    else return false;
    SaveField(); Repaint(); return true;
}

// ---------- Trabajos largos ----------
// De uno en uno; los demás esperan en cola. Cada uno lleva su propia señal de parada: al pulsar «Parar» el panel queda libre en
// el acto, y lo que quedara a medias se recoge solo en segundo plano sin que su resultado cuente ya para nada.
struct Task { std::function<void(Task*)> work, done; std::wstring name, key; int step = 0; HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, nullptr); ~Task() { CloseHandle(stop); } };
static const int kEnd = 1000;
static void Report(int v, void* t) { PostMessageW(P.wnd, WMA_IMPORT, (WPARAM)(LONG_PTR)v, (LPARAM)t); }
static void NextTask() {
    if (P.busy || P.queue.empty()) return; auto t = P.busy = P.queue.front(); P.queue.erase(P.queue.begin()); P.progress = 0; P.step = t->step; P.since = GetTickCount64(); P.anim.erase(L"avance"); P.working++;
    HANDLE h = CreateThread(nullptr, 0, [](void* p) -> DWORD { auto t = (Task*)p; CoInitializeEx(nullptr, COINIT_MULTITHREADED); t->work(t); P.working--; Report(kEnd, t); return 0; }, t, 0, nullptr); if (h) CloseHandle(h); Repaint();
}
static void Enqueue(Task* t, bool first = false) { P.queue.insert(first ? P.queue.begin() : P.queue.end(), t); NextTask(); }
static void StopAll() { for (auto t : P.queue) delete t; P.queue.clear(); if (P.busy) SetEvent(P.busy->stop); P.busy = nullptr; P.progress = -1; Say(Tr(L"Cancelado.", L"Cancelled.")); }
static void Reported(int v, Task* t) {
    bool mine = t == P.busy; if (v == kEnd) { if (mine) { P.busy = nullptr; P.progress = -1; auto f = t->done; if (f) f(t); } delete t; NextTask(); Repaint(); return; }
    if (!mine) return; if (v < 0) { P.step = v; P.progress = 0; P.since = GetTickCount64(); } else { if (P.progress == std::min(v, 100)) return; P.progress = std::min(v, 100); } Repaint();
}
static std::wstring Doing() {      // qué está pasando ahora mismo, con su cuenta
    if (!P.busy) return L""; auto& n = P.busy->name; const wchar_t* s = P.step == STEP_HELPER ? Tr(L"Preparando la ayuda (solo la primera vez)", L"Getting the helper (first time only)") : P.step == STEP_DOWNLOAD ? Tr(L"Descargando", L"Downloading") : P.step == STEP_CONVERT ? Tr(L"Convirtiendo", L"Converting") : P.step == STEP_CLEAN ? Tr(L"Preparando una copia limpia", L"Preparing a clean copy") : P.step == STEP_UPLOAD ? Tr(L"Subiendo", L"Uploading") : Tr(L"Añadiendo", L"Adding");
    auto secs = (GetTickCount64() - P.since) / 1000; std::wstring r = s; if (P.progress > 0) r += L" · " + std::to_wstring(P.progress) + L" %"; else if (secs > 1) r += L" · " + std::to_wstring(secs) + L" s"; if (!P.queue.empty()) r += Tr(L" · quedan ", L" · left: ") + std::to_wstring(P.queue.size()); if (!n.empty() && P.step != STEP_HELPER) r += L" · " + n; return r;
}

// ---------- Importación en segundo plano ----------
// Cuáles de los encontrados ya están aquí. Se mira al encontrarlos y al traer cada uno, no en cada repintado.
static void MarkFound() { auto all = CfgAll(L"traidos"); std::unordered_map<std::wstring, int> has; for (auto& i : P.items) has[i.id] = 1; for (auto& f : P.found) { auto t = all.find(FoundKey(f.file)); f.have = t != all.end() && has.count(t->second); } }
struct Job { std::wstring src, id, error, title, key; bool smooth = false, helper = false; bool quiet = false, outside = false, same = false; int into = 0; const wchar_t* install = nullptr; Shared from; };
static void Import(const std::shared_ptr<Job>& j, bool first = false); static void Arrive(const std::wstring& id, int session);
static void ImportWork(Job* j, Task* t) {
    if (j->install) {      // el conversor universal, con el instalador de aplicaciones del propio Windows
        Report(STEP_HELPER, t); wchar_t base[MAX_PATH]; ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\Microsoft\\WindowsApps\\winget.exe", base, MAX_PATH); Run(base, j->install, t->stop, [](const std::string&) {});
    }
    if (j->helper && !GetHelper(Report, t, t->stop)) { j->error = Tr(L"No se pudo preparar la ayuda. Comprueba tu conexión y prueba otra vez.", L"The helper could not be downloaded. Check your connection and try again."); return; }
    // Lo que viene de internet pasa por una carpeta temporal y por la misma importación que cualquier archivo.
    j->error.clear(); bool net = !j->from.id.empty() || IsLink(j->src); auto file = !net ? j->src : j->from.id.empty() ? Grab(j->src, Report, t, t->stop, j->error) : GalleryGet(j->from, Report, t, t->stop, j->error);
    if (!file.empty()) { static SRWLOCK one = SRWLOCK_INIT; AcquireSRWLockExclusive(&one); if (net) Report(0, t); j->id = ImportFile(file, j->smooth && j->from.id.empty(), Report, t, t->stop, j->error, j->title); if (j->error == L"=") { j->error.clear(); j->same = true; } ReleaseSRWLockExclusive(&one); }
    if (net && !file.empty()) {
        if (auto song = file.substr(0, file.find_last_of(L'.')) + L".m4a"; j->id.rfind(L"video:", 0) == 0 && Exists(song)) MoveFileExW(song.c_str(), (LibraryDir() + j->id.substr(6) + L".m4a").c_str(), MOVEFILE_COPY_ALLOWED);
        DropTemp(file);
    }
}
static void Fresh(const std::wstring& id);
static void Customise(const std::wstring& id);
static void Imported(const std::shared_ptr<Job>& j) {
    auto ask = [](const wchar_t* title, const wchar_t* text) { return MessageBoxW(P.wnd, text, title, MB_YESNO | MB_ICONQUESTION) == IDYES; };
    bool bulk = !j->key.empty(); if (j->error == L"FFMPEG" && !j->install && std::exchange(P.askedFf, true)) j->error = bulk ? L"?" : Tr(L"Ese formato necesita el conversor FFmpeg, que no está instalado.", L"That format needs the FFmpeg converter, which is not installed."); if (P.queue.empty()) P.askedFf = false;      // añadiendo muchos, se pregunta una sola vez
    if (j->error == L"FFMPEG") {
        if (!j->install && ask(Tr(L"Falta un conversor", L"Converter needed"), Tr(L"Windows no sabe leer este formato por sí solo.\n\n¿Instalar FFmpeg, el conversor universal gratuito? Se descarga con el instalador de Windows (winget), aceptando sus condiciones; son unos 250 MB y puede tardar unos minutos. Solo hace falta una vez y no se queda abierto.",
                L"Windows can't read this format on its own.\n\nInstall FFmpeg, the free universal converter? It is downloaded with the Windows installer (winget), accepting its terms; about 250 MB, so it can take a few minutes. Needed only once, and it never stays running."))) { j->install = L"install --id Gyan.FFmpeg -e --source winget --accept-source-agreements --accept-package-agreements --disable-interactivity"; Import(j, true); return; }
        j->error = Tr(L"Ese formato necesita el conversor FFmpeg, que no está instalado.", L"That format needs the FFmpeg converter, which is not installed.");
    }
    if (j->error == L"YTDLP") {
        if (!j->helper && ask(Tr(L"Vídeos de internet", L"Videos from the internet"), Tr(L"Para traer vídeos de YouTube y otras páginas hace falta yt-dlp, un programa gratuito y de código abierto.\n\n¿Descargarlo de su página oficial? Son unos 25 MB (y 45 más si falta Deno, que YouTube necesita). Se guarda junto a tus fondos, no instala nada en Windows y no se queda abierto.\n\nÚsalo con vídeos tuyos o que tengas permiso para descargar.",
                L"To bring in videos from YouTube and other sites you need yt-dlp, a free, open-source program.\n\nDownload it from its official page? About 25 MB (plus 45 if Deno, needed by YouTube, is missing). It is kept next to your wallpapers, installs nothing in Windows and never stays running.\n\nUse it with your own videos or ones you are allowed to download."))) { j->helper = true; Import(j, true); return; }
        j->error = Tr(L"Para ese enlace hace falta yt-dlp.", L"That link needs yt-dlp.");
    }
    if (bulk) {
        if (j->id.empty()) P.lost++; else { P.got++; if (TitleOf(j->id) != j->title) CfgPut(L"nombres", j->id, j->title.c_str()); CfgPut(L"traidos", j->key, j->id.c_str()); Refresh(); MarkFound(); }
        if (!P.queue.empty()) return; Say((P.got == 1 ? std::wstring(Tr(L"1 fondo traído", L"1 wallpaper brought in")) : std::to_wstring(P.got) + Tr(L" fondos traídos", L" wallpapers brought in")) + (P.lost ? Tr(L"; no se pudieron leer: ", L"; could not be read: ") + std::to_wstring(P.lost) : std::wstring()) + L"."); P.got = P.lost = 0;
        if (!CfgKeys(L"pendiente").empty()) if (HANDLE h = Launch(L"--optimizar")) CloseHandle(h); return;
    }
    if (j->id.empty()) { Say(j->error); return; }
    if (j->into) { Arrive(j->id, j->into); return; }
    if (!j->from.id.empty()) {
        CfgPut(L"nombres", j->id, j->from.title.c_str()); CfgPut(L"autores", j->id, (j->from.author + L" · " + j->from.license).c_str()); CfgPut(L"galeria", j->from.id, j->id.c_str());
        Refresh(); if (P.queue.empty() && !j->quiet) Use(j->id); Say(Tr(L"Descargado. Lo tienes también en Inicio.", L"Downloaded. It is in Home too.")); return;
    }
    if (!j->outside && !P.queue.empty()) { Refresh(); Repaint(); return; }      // de una carpeta entera solo se pone el último: cambiar de fondo trescientas veces no es añadir
    P.show = 0; P.field[L"#buscar"].clear();
    if (j->same) { Refresh(); Use(j->id); if (j->outside && P.queue.empty()) Customise(j->id); else { P.page = PAGE_HOME; P.reveal = j->id; } Say(Tr(L"Ese ya lo tenías. Puesto.", L"You already had that one. It is in use.")); return; }
    Refresh(); Use(j->id); if (j->outside && P.queue.empty()) { Fresh(j->id); return; } P.page = PAGE_HOME; P.reveal = j->id;
    if (P.queue.empty()) { StartEdit(j->id); Say(Tr(L"Ya está puesto. Escribe un nombre o pulsa Intro.", L"Done and in use. Type a name or press Enter.")); }
    if (!CfgKeys(L"pendiente").empty()) if (HANDLE h = Launch(L"--optimizar")) CloseHandle(h);
}
static void Import(const std::shared_ptr<Job>& j, bool first) {
    auto t = new Task; t->name = !j->from.id.empty() ? j->from.title : IsLink(j->src) ? L"" : j->src.substr(j->src.find_last_of(L'\\') + 1); t->step = j->install || j->helper ? STEP_HELPER : !j->from.id.empty() || IsLink(j->src) ? STEP_DOWNLOAD : 0; t->key = j->from.id;
    t->work = [j](Task* t) { ImportWork(j.get(), t); }; t->done = [j](Task*) { Imported(j); }; Enqueue(t, first);
}
static bool Outside = false;      // lo que se está añadiendo viene del Explorador
static void AddFile(const std::wstring& src) { auto j = std::make_shared<Job>(); j->src = src; j->outside = Outside; j->smooth = CfgInt(L"bucle", 0) != 0; Import(j); }
static const wchar_t kTypes[] = L"*.crea;*.pkg;*.mp4;*.mov;*.m4v;*.mkv;*.webm;*.avi;*.wmv;*.ts;*.m2ts;*.mts;*.mpg;*.mpeg;*.3gp;*.3g2;*.asf;*.flv;*.f4v;*.vob;*.ogv;*.divx;*.mxf;*.y4m;*.gif;*.webp;*.jpg;*.jpeg;*.jfif;*.png;*.bmp;*.tif;*.tiff;*.heic;*.heif;*.avif;*.jxl;*.jxr;*.dds;*.ico";
static bool IntoEditor(const std::wstring& path);
static void Add(const std::wstring& path, int deep = 0) {      // un archivo, o todos los de una carpeta y las que tenga dentro
    if (!deep && IntoEditor(path)) return;
    if (IsLink(path) || !(GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_DIRECTORY)) { AddFile(path); return; }
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((path + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; auto all = L";" + std::wstring(kTypes) + L";";
    do { std::wstring s = f.cFileName; auto d = s.find_last_of(L'.'); if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_HIDDEN)) && s[0] != L'.' && deep < 4) { Add(path + L"\\" + s, deep + 1); continue; } if (P.queue.size() >= 2000) break; if (d == s.npos || (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue; auto e = L";*" + s.substr(d) + L";"; CharLowerW(e.data()); if (all.find(e) != all.npos) AddFile(path + L"\\" + s); } while (FindNextFileW(h, &f));
    FindClose(h);
}
static std::wstring Clip(bool raw = false) { std::wstring s; if (OpenClipboard(P.wnd)) { if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto t = (const wchar_t*)GlobalLock(h)) { s = t; GlobalUnlock(h); } CloseClipboard(); } if (raw) return s; auto a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n"); return a == s.npos ? L"" : s.substr(a, b - a + 1); }
static void PasteLink() {
    auto s = Clip(); if (!IsLink(s)) { Say(Tr(L"Copia la dirección de un vídeo (por ejemplo, de YouTube) y pulsa aquí otra vez.", L"Copy the address of a video (for example, from YouTube) and press here again.")); return; }
    P.page = PAGE_HOME; AddFile(s);
}
static void AddDrop(HDROP d) {
    for (UINT i = 0, n = DragQueryFileW(d, ~0u, nullptr, 0); i < n; i++) { std::wstring s(DragQueryFileW(d, i, nullptr, 0), 0); DragQueryFileW(d, i, s.data(), (UINT)s.size() + 1); Add(s); }
    if (!P.creator) P.page = PAGE_HOME; Repaint();
}
static void Folder() {      // una carpeta entera
    Com<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(d.put())))) return; d->SetTitle(Tr(L"Elige una carpeta con vídeos o imágenes", L"Choose a folder with videos or pictures")); d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); if (FAILED(d->Show(P.wnd))) return;
    Com<IShellItem> s; LPWSTR w; if (SUCCEEDED(d->GetResult(s.put())) && SUCCEEDED(s->GetDisplayName(SIGDN_FILESYSPATH, &w))) { Add(w); CoTaskMemFree(w); }
}
static void Browse() {
    Com<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(d.put())))) return;
    COMDLG_FILTERSPEC f[] = {{Tr(L"Vídeos e imágenes", L"Videos and images"), kTypes}, {Tr(L"Todos", L"All files"), L"*.*"}};
    d->SetFileTypes(2, f); d->SetTitle(Tr(L"Elige vídeos o imágenes", L"Choose videos or images")); d->SetOptions(FOS_ALLOWMULTISELECT | FOS_FILEMUSTEXIST | FOS_FORCEFILESYSTEM);
    if (FAILED(d->Show(P.wnd))) return;
    Com<IShellItemArray> a; DWORD n = 0; if (FAILED(d->GetResults(a.put()))) return; a->GetCount(&n);
    for (DWORD i = 0; i < n; i++) { Com<IShellItem> s; LPWSTR w; if (SUCCEEDED(a->GetItemAt(i, s.put())) && SUCCEEDED(s->GetDisplayName(SIGDN_FILESYSPATH, &w))) { AddFile(w); CoTaskMemFree(w); } }
}

// ---------- Dibujo ----------
static void DropSamples(); static std::unordered_map<std::wstring, Com<IDWriteTextLayout>> Said; static size_t SaidMost = 260;
static void DropTarget() { StageLend(nullptr, nullptr, nullptr); for (auto& [k, v] : P.live) { v.bmp.reset(); v.gen = -1; } DropSamples(); P.layer.reset(); P.layered = false; P.ramps.clear(); P.halos.clear(); P.stamp.reset(); P.mist.reset(); P.mistOf.clear(); P.grad.reset(); P.br.reset(); P.rt.reset(); P.d2dev.reset(); P.swap.reset(); P.paper.reset(); P.copy.reset(); P.rough = false; P.gpu.reset(); P.dev.reset(); P.pics.clear(); for (auto& i : P.items) { i.thumb.reset(); i.tried = false; } }
static bool Canvas() {      // la imagen de la ventana, donde pinta Direct2D
    Com<IDXGISurface> f; Com<ID2D1Bitmap1> b;
    if (P.rough) {      // con el procesador se pinta en una hoja y se pasa a la ventana a la manera clásica
        RECT r; GetClientRect(P.wnd, &r); D3D11_TEXTURE2D_DESC t{UINT(std::max(8L, r.right)), UINT(std::max(8L, r.bottom)), 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0}; if (FAILED(P.dev->CreateTexture2D(&t, nullptr, P.paper.put()))) return false;
        t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; if (FAILED(P.dev->CreateTexture2D(&t, nullptr, P.copy.put())) || FAILED(P.paper->QueryInterface(f.put()))) return false;
    } else if (FAILED(P.swap->GetBuffer(0, IID_PPV_ARGS(f.put())))) return false; auto q = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96 * P.dpi, 96 * P.dpi); if (FAILED(P.rt->CreateBitmapFromDxgiSurface(f, q, b.put()))) return false; P.rt->SetDpi(96 * P.dpi, 96 * P.dpi); P.rt->SetTarget(b); return true;
}
static void Shades() { D2D1_GRADIENT_STOP g[] = {{0, C(kAcc2)}, {1, C(kAcc3)}}; Com<ID2D1GradientStopCollection> sc; P.rt->CreateGradientStopCollection(g, 2, sc.put()); P.rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, 0}, {1, 1}), sc, P.grad.put()); }
// Abrir la gráfica es lo que más tarda (lo pone el controlador, más de medio segundo): empieza a la vez que el programa, en otro hilo.
// Mientras, la ventana ya se enseña pintada con el procesador, que está listo en un momento; al llegar la gráfica se pasa a ella sin que se note.
static HANDLE Early = nullptr;
static struct { Com<ID3D11Device> dev, dev0; Com<ID3D11DeviceContext> gpu, gpu0; volatile LONG ready = 0; HANDLE soon = nullptr; } Dawn;      // dev0: el procesador; soon: ya se puede usar
static bool Awake(Com<ID3D11Device>& dev, Com<ID3D11DeviceContext>& gpu, bool quick = false) { HRESULT hr = E_FAIL; UINT base = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS; for (auto [t, extra] : {std::pair{D3D_DRIVER_TYPE_HARDWARE, UINT(D3D11_CREATE_DEVICE_VIDEO_SUPPORT)}, {D3D_DRIVER_TYPE_HARDWARE, 0u}, {D3D_DRIVER_TYPE_WARP, 0u}}) if (FAILED(hr) && (!quick || t == D3D_DRIVER_TYPE_WARP)) hr = D3D11CreateDevice(nullptr, t, nullptr, base | extra, nullptr, 0, D3D11_SDK_VERSION, dev.put(), nullptr, gpu.put()); return SUCCEEDED(hr); }
static void WakeEarly() {      // uno detrás del otro, en el mismo hilo: abrirlos a la vez los pone en cola igual
    if (Early) return; InterlockedExchange(&Dawn.ready, 0); if (Dawn.soon) ResetEvent(Dawn.soon); else Dawn.soon = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    Early = CreateThread(nullptr, 0, [](void*) -> DWORD { Awake(Dawn.dev0, Dawn.gpu0, true); SetEvent(Dawn.soon); Awake(Dawn.dev, Dawn.gpu); InterlockedExchange(&Dawn.ready, 1); if (P.wnd) PostMessageW(P.wnd, WMA_GPU, 0, 0); return 0; }, nullptr, 0, nullptr);
}
static bool Target() {
    if (P.rt) return true; RECT r; GetClientRect(P.wnd, &r); UINT w = std::max(8L, r.right), h = std::max(8L, r.bottom); WakeEarly(); WaitForSingleObject(Dawn.soon, INFINITE); MemoryBarrier(); bool rough = !Dawn.ready && Dawn.dev0; if (rough) { P.dev = std::move(Dawn.dev0); P.gpu = std::move(Dawn.gpu0); } ULONGLONG t0 = GetTickCount64(); auto lap = [&t0](const wchar_t* w) { if (Tracing()) Log(L"  %s: %d ms", w, int(GetTickCount64() - t0)); };
    if (!rough) { HANDLE e = std::exchange(Early, nullptr); WaitForSingleObject(e, INFINITE); CloseHandle(e); P.dev = std::move(Dawn.dev); P.gpu = std::move(Dawn.gpu); Dawn.dev0.reset(); Dawn.gpu0.reset(); if (!P.dev) return false; } P.rough = rough; lap(rough ? L"procesador" : L"gráfica");
    Com<IDXGIDevice1> d; Com<IDXGIAdapter> a; Com<IDXGIFactory2> f; P.dev->QueryInterface(d.put()); d->SetMaximumFrameLatency(1); d->GetAdapter(a.put()); a->GetParent(IID_PPV_ARGS(f.put())); DXGI_SWAP_CHAIN_DESC1 q{}; q.Width = w; q.Height = h; q.Format = DXGI_FORMAT_B8G8R8A8_UNORM; q.SampleDesc.Count = 1; q.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; q.BufferCount = 2; q.Scaling = DXGI_SCALING_NONE; q.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; q.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    if ((!P.rough && FAILED(f->CreateSwapChainForHwnd(P.dev, P.wnd, &q, nullptr, nullptr, P.swap.put()))) || FAILED(P.d2d->CreateDevice(d, P.d2dev.put())) || FAILED(P.d2dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, P.rt.put())) || !Canvas()) { DropTarget(); return false; } lap(L"lienzo"); if (!P.rough) f->MakeWindowAssociation(P.wnd, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
    P.rt->CreateSolidColorBrush(C(0), P.br.put()); P.rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); P.d2d->QueryInterface(P.mt.put()); if (!P.rough) StageLend(P.dev, P.gpu, P.mt); Shades(); P.pics.clear(); for (auto& i : P.items) { i.thumb.reset(); i.tried = false; } return true;
}
// Imagen en vivo de un escenario: es una textura de la misma gráfica, así que no se copia nada.
static Screen& Play(const std::wstring& key, int fps = 30) { auto& q = P.live[key]; if (!q.s) { StageOpen(P.wnd); q.s = StageNew(fps); } return q; }
static ID2D1Bitmap1* See(Screen& q, StageView* out = nullptr) {
    if (!q.s) return nullptr; auto v = StageSee(q.s); if (out) *out = v; if (!v.ok) return nullptr; if (v.gen != q.gen) { Com<ID3D11Texture2D> t; *t.put() = StageTake(q.s); Com<IDXGISurface> f; q.bmp.reset(); q.gen = v.gen; if (!t || FAILED(t->QueryInterface(f.put()))) return nullptr; auto bp = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96); P.rt->CreateBitmapFromDxgiSurface(f, bp, q.bmp.put()); }
    q.drawn = true; return q.bmp;
}
static void Curtain() { for (auto& [k, q] : P.live) if (q.s && k != L"muestra") StageShow(q.s, q.drawn || q.box.right > q.box.left); }      // tras pintar: para los escenarios que ya no se ven
static void Fill(D2D1_RECT_F r, float rad, D2D1_COLOR_F c) { P.br->SetColor(c); rad *= kRound; P.rt->FillRoundedRectangle({r, rad, rad}, P.br); }
static void Stroke(D2D1_RECT_F r, float rad, D2D1_COLOR_F c, float w, ID2D1StrokeStyle* st = nullptr) { P.br->SetColor(c); rad *= kRound; P.rt->DrawRoundedRectangle({r, rad, rad}, P.br, w, st); }
static void Pic(ID2D1Bitmap* b, D2D1_RECT_F box, D2D1_RECT_F clip, float rad, float a = 1, float grow = 1, bool fine = false) {      // llena «box» sin deformar y enseña solo «clip»
    if (!b) return; rad *= kRound; auto s = b->GetSize(); float z = std::max((box.right - box.left) / s.width, (box.bottom - box.top) / s.height) * grow; auto& q = P.stamp; if (!q) P.rt->CreateBitmapBrush(b, D2D1::BitmapBrushProperties1(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR), D2D1::BrushProperties(1), q.put()); if (!q) return;
    q->SetBitmap(b); q->SetOpacity(a); q->SetInterpolationMode1(fine && !P.rough ? D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC : D2D1_INTERPOLATION_MODE_LINEAR); q->SetTransform(D2D1::Matrix3x2F::Scale(z, z) * D2D1::Matrix3x2F::Translation((box.left + box.right - s.width * z) / 2, (box.top + box.bottom - s.height * z) / 2)); if (rad > 0) P.rt->FillRoundedRectangle({clip, rad, rad}, q); else P.rt->FillRectangle(clip, q); q->SetBitmap(nullptr);      // sin retener una miniatura que ya se ha soltado
}
// Coloca una imagen en vivo. Al preparar la capa de encima (ghost) solo deja el hueco; así, con cada imagen nueva basta pintar dos cosas.
static void Live(Screen& q, ID2D1Bitmap1* b, D2D1_RECT_F all, D2D1_RECT_F clip, float rad, float a = 1, float grow = 1) {
    if (P.ghost) { P.br->SetColor({0, 0, 0, 0}); P.rt->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY); rad *= kRound; if (rad > 0) P.rt->FillRoundedRectangle({clip, rad, rad}, P.br); else P.rt->FillRectangle(clip, P.br); P.rt->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER); return; }
    q.all = all; q.clip = clip; q.rad = rad; q.grow = grow; q.solid = b && a > .995f; Pic(b, all, clip, rad, a, grow);
}
static void Pulse(D2D1_RECT_F r, std::function<void()> f) { if (P.ghost) return; f(); P.beats.push_back({r, std::move(f)}); }
// Crear un degradado cuesta más que pintarlo. Los que se repiten (el pie de cada tarjeta, los halos) se guardan por sus colores.
static ULONGLONG Dye8(D2D1_COLOR_F c) { auto b = [](float v) { return ULONGLONG(std::clamp(v, 0.f, 1.f) * 255 + .5f); }; return b(c.a) << 24 | b(c.r) << 16 | b(c.g) << 8 | b(c.b); }
static void Ramp(D2D1_RECT_F r, D2D1_POINT_2F a, D2D1_POINT_2F b, D2D1_COLOR_F x, D2D1_COLOR_F y, float rad = 0) {
    if (P.ramps.size() > 90) P.ramps.clear(); auto& q = P.ramps[Dye8(x) << 32 | Dye8(y)]; if (!q) { D2D1_GRADIENT_STOP g[] = {{0, x}, {1, y}}; Com<ID2D1GradientStopCollection> sc; P.rt->CreateGradientStopCollection(g, 2, sc.put()); P.rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(a, b), sc, q.put()); if (!q) return; }
    q->SetStartPoint(a); q->SetEndPoint(b); rad *= kRound; if (rad > 0) P.rt->FillRoundedRectangle({r, rad, rad}, q); else P.rt->FillRectangle(r, q);
}
static void Halo(D2D1_POINT_2F c, float rx, float ry, UINT col, float a) {
    if (P.halos.size() > 40) P.halos.clear(); auto& q = P.halos[Dye8(C(col, a))]; if (!q) { D2D1_GRADIENT_STOP g[] = {{0, C(col, a)}, {.45f, C(col, a * .42f)}, {1, C(col, 0)}}; Com<ID2D1GradientStopCollection> sc; P.rt->CreateGradientStopCollection(g, 3, sc.put()); P.rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(c, {0, 0}, rx, ry), sc, q.put()); if (!q) return; }
    q->SetCenter(c); q->SetRadiusX(rx); q->SetRadiusY(ry); P.rt->FillRectangle({c.x - rx, c.y - ry, c.x + rx, c.y + ry}, q); }      // un foco de luz
static ID2D1Brush* Grad(D2D1_RECT_F r, float a = 1) { P.grad->SetStartPoint({r.left, r.top}); P.grad->SetEndPoint({r.right, r.bottom}); P.grad->SetOpacity(a); return P.grad; }
static void FillAcc(D2D1_RECT_F r, float rad, float a = 1) { rad *= kRound; P.rt->FillRoundedRectangle({r, rad, rad}, Grad(r, a)); }
static void Line(float x0, float y, float x1) { P.br->SetColor(C(0xFFFFFF, .09f)); P.rt->DrawLine({x0, y}, {x1, y}, P.br, 1); }
enum { LEFT, CENTER, RIGHT };
// Componer un texto cuesta más que pintarlo: los que se repiten se guardan ya compuestos.
static IDWriteTextLayout* Lay(const std::wstring& s, IDWriteTextFormat* f, float w, float h, int align) {
    wchar_t t[48]; swprintf_s(t, L"|%p|%.1f|%.1f|%d", (void*)f, w, h, align); auto key = s + t; auto it = Said.find(key); if (it != Said.end()) return it->second; if (Said.size() > SaidMost) Said.clear();
    f->SetTextAlignment(align == CENTER ? DWRITE_TEXT_ALIGNMENT_CENTER : align == RIGHT ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING); auto& l = Said[key]; P.dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, std::max(0.f, w), std::max(0.f, h), l.put()); return l;
}
static void Hear(D2D1_RECT_F r, const std::wstring& s, int align);
static void Text(const std::wstring& s, IDWriteTextFormat* f, D2D1_RECT_F r, D2D1_COLOR_F c, int align = LEFT) { if (s.empty()) return; Hear(r, s, align); if (auto l = Lay(s, f, r.right - r.left, r.bottom - r.top, align)) { P.br->SetColor(c); P.rt->DrawTextLayout({r.left, r.top}, l, P.br, D2D1_DRAW_TEXT_OPTIONS_CLIP); } }
static float Tall(const std::wstring& s, IDWriteTextFormat* f, float w) { DWRITE_TEXT_METRICS m{}; if (auto l = Lay(s, f, w, 2000, LEFT)) l->GetMetrics(&m); return m.height; }
static float Width(const std::wstring& s, IDWriteTextFormat* f) { DWRITE_TEXT_METRICS m{}; if (auto l = Lay(s, f, 2000, 100, LEFT)) l->GetMetrics(&m); return m.widthIncludingTrailingWhitespace; }
static int AddHit(D2D1_RECT_F r, std::function<void()> a, bool scrolls = false, std::function<void()> alt = nullptr) {
    P.hits.push_back({r, std::move(a), std::move(alt), scrolls, nullptr, 0}); return (int)P.hits.size() - 1;
}
static bool Ringed = false;      // alguien ha dibujado ya el anillo del teclado en este repintado
static void FocusRing(int i, D2D1_RECT_F r, float rad) {
    if (P.keys && P.focus == i && (Ringed = true)) Stroke({r.left - 3, r.top - 3, r.right + 3, r.bottom + 3}, rad + 3, C(0xFFFFFF), 2);
}
// Transición suave hacia un valor. Solo se repinta mientras algo se está moviendo.
static float To(const std::wstring& key, float target) {
    auto it = P.anim.find(key); if (it == P.anim.end() || !P.motion) { P.anim[key] = target; return target; }
    float& v = it->second; v += (target - v) * P.pace;
    if (std::abs(target - v) < .004f) v = target; else P.moving = true;
    return v;
}
static D2D1_COLOR_F Mix(UINT a, UINT b, float k, float alpha = 1) { auto x = C(a), y = C(b); return {x.r + (y.r - x.r) * k, x.g + (y.g - x.g) * k, x.b + (y.b - x.b) * k, alpha}; }

// Logotipo: tres láminas apiladas.
static void Logo(float cx, float cy, float s, bool white) {
    for (int k = 2; k >= 0; k--) {
        Com<ID2D1PathGeometry> g; Com<ID2D1GeometrySink> k_; P.d2d->CreatePathGeometry(g.put()); g->Open(k_.put());
        float y = cy + (k - 1) * s * .21f; D2D1_POINT_2F p[] = {{cx + s * .46f, y}, {cx, y + s * .27f}, {cx - s * .46f, y}};
        k_->BeginFigure({cx, y - s * .27f}, D2D1_FIGURE_BEGIN_FILLED); k_->AddLines(p, 3); k_->EndFigure(D2D1_FIGURE_END_CLOSED); k_->Close();
        P.br->SetColor(C(kInk, .9f)); if (k < 2) P.rt->DrawGeometry(g, P.br, s * .15f, P.round);
        ID2D1Brush* b = P.br;
        if (white) P.br->SetColor(C(0xFFFFFF, k == 0 ? 1 : k == 1 ? .8f : .55f)); else if (k == 1) P.br->SetColor(C(0xDCE4FF)); else if (k == 2) P.br->SetColor(C(0x3E56C8)); else b = Grad({cx - s * .4f, cy - s * .5f, cx + s * .4f, cy + s * .2f});
        P.rt->FillGeometry(g, b); P.rt->DrawGeometry(g, b, s * .06f, P.round);
    }
}

static void Decode(IWICBitmapDecoder* d, Com<ID2D1Bitmap>& out) {
    Com<IWICBitmapFrameDecode> f; Com<IWICBitmapScaler> s; Com<IWICFormatConverter> c; UINT w, h; if (!d || FAILED(d->GetFrame(0, f.put())) || FAILED(f->GetSize(&w, &h)) || !w || !h || double(w) * h > 4e6) return;
    UINT tw = std::min(w, UINT(320 * P.dpi)), th = std::max(1u, UINT(double(tw) * h / w)); P.wic->CreateBitmapScaler(s.put()); P.wic->CreateFormatConverter(c.put());
    if (SUCCEEDED(s->Initialize(f, tw, th, WICBitmapInterpolationModeFant)) && SUCCEEDED(c->Initialize(s, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) P.rt->CreateBitmapFromWicBitmap(c, nullptr, out.put());
}
// Las miniaturas se leen en otros dos hilos: con cientos de fondos la ventana nunca se para a esperarlas. Aquí solo se suben a la gráfica,
// y las que quedan lejos de la vista se sueltan (Cards). Los hilos se van solos cuando no hay nada que leer.
struct Leaf { UINT w = 0, h = 0; std::vector<BYTE> px; };
static struct { SRWLOCK lock = SRWLOCK_INIT; struct Want { std::wstring key, path; bool big; }; std::vector<Want> want; std::unordered_map<std::wstring, std::shared_ptr<Leaf>> done; HANDLE wake = nullptr; int hands = 0, busy = 0; volatile LONG told = 0; } Mi;
static std::shared_ptr<Leaf> ReadLeaf(std::wstring key, const std::wstring& path, bool big) {
    bool mist = key.rfind(L"niebla:", 0) == 0; if (mist) key.erase(0, 7);
    auto l = std::make_shared<Leaf>(); Com<IWICBitmapDecoder> d; Com<IWICStream> st; Com<IWICBitmapFrameDecode> f; Com<IWICBitmapScaler> s; Com<IWICFormatConverter> c; UINT w = 0, h = 0; if (!P.wic) return l;
    if (key.rfind(L"escena:", 0) == 0) { DWORD n = 0; auto p = Resource((L"MINI_" + key.substr(7)).c_str(), n); if (!p) return l; P.wic->CreateStream(st.put()); st->InitializeFromMemory((BYTE*)p, n); P.wic->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, d.put()); }      // incluidas en el programa
    else if (!path.empty()) P.wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put());
    if (!d || FAILED(d->GetFrame(0, f.put())) || FAILED(f->GetSize(&w, &h)) || !w || !h || double(w) * h > 4e8) return l; UINT tw = mist ? 16 : std::min(w, UINT((big ? 720 : 320) * P.dpi)), th = std::max(1u, UINT(double(tw) * h / w)); if (th > 4096 || FAILED(P.wic->CreateBitmapScaler(s.put())) || FAILED(P.wic->CreateFormatConverter(c.put()))) return l;
    if (FAILED(s->Initialize(f, tw, th, WICBitmapInterpolationModeFant)) || FAILED(c->Initialize(s, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return l;
    l->px.resize(size_t(tw) * th * 4); if (SUCCEEDED(c->CopyPixels(nullptr, tw * 4, (UINT)l->px.size(), l->px.data()))) { l->w = tw; l->h = th; } return l;
}
static bool OneLeaf() {      // lee la que se pidió la última; falso si no queda ninguna
    AcquireSRWLockExclusive(&Mi.lock); if (Mi.want.empty()) { ReleaseSRWLockExclusive(&Mi.lock); return false; } auto w = Mi.want.back(); Mi.want.pop_back(); Mi.busy++; ReleaseSRWLockExclusive(&Mi.lock); auto l = ReadLeaf(w.key, w.path, w.big);
    AcquireSRWLockExclusive(&Mi.lock); Mi.done[w.key + (w.big ? L"\x1" : L"")] = l; Mi.busy--; ReleaseSRWLockExclusive(&Mi.lock); if (P.wnd && !InterlockedExchange(&Mi.told, 1)) PostMessageW(P.wnd, WMA_LEAF, 0, 0); return true;
}
static void AskLeaf(const std::wstring& key, const std::wstring& path, bool big = false) {
    AcquireSRWLockExclusive(&Mi.lock); bool have = Mi.done.count(key + (big ? L"\x1" : L"")) || std::any_of(Mi.want.begin(), Mi.want.end(), [&](auto& w) { return w.key == key && w.big == big; }); if (!have) { Mi.want.push_back({key, path, big}); if (Mi.want.size() > 48) Mi.want.erase(Mi.want.begin()); }      // al pasar deprisa, las que ya se han ido de la vista no se leen
    if (!Mi.wake) Mi.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); bool more = !have && Mi.hands < 2; if (more) Mi.hands++; ReleaseSRWLockExclusive(&Mi.lock); if (have) return; SetEvent(Mi.wake);
    if (more) CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { CoInitializeEx(nullptr, COINIT_MULTITHREADED); for (;;) { while (OneLeaf()) SetEvent(Mi.wake); if (WaitForSingleObject(Mi.wake, 4000) != WAIT_TIMEOUT) continue; AcquireSRWLockExclusive(&Mi.lock); bool go = Mi.want.empty(); if (go) Mi.hands--; ReleaseSRWLockExclusive(&Mi.lock); if (go) { CoUninitialize(); return 0; } } }, nullptr, 0, nullptr));
}
// Verdadero cuando ya se sabe: con imagen, o sin ella si el archivo no se puede leer.
static bool TakeLeaf(const std::wstring& key, const std::wstring& path, Com<ID2D1Bitmap>& out, bool big = false) {
    std::shared_ptr<Leaf> l; AcquireSRWLockExclusive(&Mi.lock); if (auto d = Mi.done.find(key + (big ? L"\x1" : L"")); d != Mi.done.end()) { l = d->second; if (!P.rough) Mi.done.erase(d); } ReleaseSRWLockExclusive(&Mi.lock); if (!l) { AskLeaf(key, path, big); return false; }
    if (l->w) { P.rt->CreateBitmap({l->w, l->h}, l->px.data(), l->w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), out.put()); P.anim[L"mini" + key] = GetTickCount64() - P.born > 1500 ? 0.f : 1.f; } return true;
}
// La luz de tu fondo por toda la ventana: la propia imagen reducida a 16 puntos de ancho y vuelta a estirar. Parece un desenfoque enorme y cuesta lo que pintar una foto.
#include "aire.h"
static std::wstring ThumbPath(const std::wstring& id);
static void Mist() {
    if (P.mistOf != P.current) { Com<ID2D1Bitmap> b; if (TakeLeaf(L"niebla:" + P.current, ThumbPath(P.current), b)) { P.mist = b; P.mistOf = P.current; P.anim[L"niebla"] = P.painted && GetTickCount64() - P.born > 1500 ? 0.f : 1.f; } }
    if (Stark()) return; if (int air = P.creator ? AIR_MIST : Air(); air != AIR_MIST) { if (!P.rough || air != AIR_NONE) Decor(air); return; } if (!P.mist) { Halo({P.w * .22f, 0}, P.w * .55f, P.h * .66f, Lit.a, .15f); Halo({P.w, P.h}, P.w * .5f, P.h * .6f, Lit.b, .10f); return; }
    float shine = std::max(Shine(Lit.a), Shine(Lit.b)); D2D1_RECT_F all{0, 0, P.w, P.h}; if (Ink() != INK_BLACK && Ink() != INK_GREY) Pic(P.mist, all, all, 0, std::clamp(.40f - .16f * shine, .2f, .4f) * To(L"niebla", 1.f), 1.15f, true); Ramp(all, {0, 0}, {0, P.h}, C(kInk, .18f), C(kInk, .80f));
}
static std::wstring ThumbPath(const std::wstring& id) { return id == L"original" ? OriginalFor(P.mons.empty() ? L"" : P.mons[0].key) : id.rfind(L"escena:", 0) == 0 ? L"" : PosterPath(id, 0, 0); }
static void Thumb(Item& i) { if (!i.thumb && !i.tried) i.tried = TakeLeaf(i.id, ThumbPath(i.id), i.thumb, i.big); }
static void Enlarge(Item& i) { if (i.big) return; i.big = true; Com<ID2D1Bitmap> b; i.tried = TakeLeaf(i.id, ThumbPath(i.id), b, true); if (b) i.thumb = b; }      // mientras llega la grande se sigue viendo la pequeña
static void FirstLeaves() {      // las que se van a ver nada más abrir
    for (auto& i : P.items) if (i.id == P.current) i.big = true; if (!CfgInt(L"rejilla", 0) && !P.items.empty()) P.items[0].big = true; for (size_t k = std::min<size_t>(P.items.size(), 9); k-- > 0;) AskLeaf(P.items[k].id, ThumbPath(P.items[k].id), P.items[k].big); AskLeaf(P.current, ThumbPath(P.current), true); AskLeaf(L"niebla:" + P.current, ThumbPath(P.current));
    while (OneLeaf()) {} for (int k = 0; k < 40; k++) { AcquireSRWLockShared(&Mi.lock); bool wait = Mi.busy > 0; ReleaseSRWLockShared(&Mi.lock); if (!wait) break; Sleep(5); }
}

static bool Light(const std::wstring& id, UINT& a, UINT& b) {
    if (!P.wic || id.empty()) return false; Com<IWICBitmapDecoder> d; Com<IWICStream> st; if (id.rfind(L"escena:", 0) == 0) { DWORD n = 0; auto p = Resource((L"MINI_" + id.substr(7)).c_str(), n); if (!p) return false; P.wic->CreateStream(st.put()); st->InitializeFromMemory((BYTE*)p, n); P.wic->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, d.put()); } else { auto p = id == L"original" ? OriginalFor(P.mons.empty() ? L"" : P.mons[0].key) : PosterPath(id, 0, 0); if (p.empty()) return false; P.wic->CreateDecoderFromFilename(p.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put()); }
    Com<IWICBitmapFrameDecode> f; Com<IWICBitmapScaler> z; Com<IWICFormatConverter> c; UINT iw = 0, ih = 0; if (!d || FAILED(d->GetFrame(0, f.put())) || FAILED(f->GetSize(&iw, &ih)) || double(iw) * ih > 4e8) return false; P.wic->CreateBitmapScaler(z.put()); P.wic->CreateFormatConverter(c.put()); BYTE px[36 * 20 * 4]; if (FAILED(z->Initialize(f, 36, 20, WICBitmapInterpolationModeFant)) || FAILED(c->Initialize(z, GUID_WICPixelFormat32bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(c->CopyPixels(nullptr, 36 * 4, sizeof px, px))) return false;
    float w[24]{}, hx[24]{}, hy[24]{}, all = 0; for (int i = 0; i < 36 * 20; i++) { float B = px[i * 4] / 255.f, G_ = px[i * 4 + 1] / 255.f, R_ = px[i * 4 + 2] / 255.f, x = std::max({R_, G_, B}), n = std::min({R_, G_, B}), e = x - n; if (e < .04f) continue; float h = 60 * (x == R_ ? std::fmod((G_ - B) / e + 6, 6.f) : x == G_ ? (B - R_) / e + 2 : (R_ - G_) / e + 4), k = e * (.3f + x); int q = int(h / 15) % 24; w[q] += k; hx[q] += k * std::cos(h * .0174533f); hy[q] += k * std::sin(h * .0174533f); all += k; }
    if (all < 6) { a = 0x9FB2D9; b = 0x7C86B8; return true; } auto sum = [&](int q) { return w[q] + .6f * (w[(q + 1) % 24] + w[(q + 23) % 24]); }; int one = 0, two = -1; for (int q = 1; q < 24; q++) if (sum(q) > sum(one)) one = q; for (int q = 0; q < 24; q++) { int far_ = std::abs(q - one); far_ = std::min(far_, 24 - far_); if (far_ >= 3 && w[q] > all * .05f && (two < 0 || sum(q) > sum(two))) two = q; }
    auto hue = [&](int q) { float h = std::atan2(hy[q], hx[q]) * 57.2958f; return h < 0 ? h + 360 : h; }; float h1 = hue(one), h2 = two < 0 ? std::fmod(h1 + 38, 360.f) : hue(two); a = Hsl(h1, .82f, .64f); b = Hsl(h2, .72f, .60f); return true;
}

// ---------- Ajustes: una sola lista para el lateral de Inicio y la página Ajustes ----------
struct Setting { const wchar_t *icon, *name, *help; bool (*get)(); void (*flip)(); };
static const Setting kSettings[] = {
    {L"\xE7C4", Tr(L"Animar solo sin ventanas", L"Only without windows"), Tr(L"Se mueve únicamente cuando casi todo el escritorio está a la vista. Gasta aún menos.", L"Moves only while most of the desktop is in view. Uses even less."), [] { return CfgInt(L"ahorro", 0) != 0; }, [] { CfgSet(L"ahorro", CfgInt(L"ahorro", 0) ? L"0" : L"1"); Tell(WMA_RELOAD); }},
    {L"\xE8EE", Tr(L"Suavizar el bucle al añadir", L"Smooth loop when adding"), Tr(L"Funde el final de tus vídeos con el principio para que no se note el corte.", L"Blends the end of your videos into the start so the cut is invisible."), [] { return CfgInt(L"bucle", 0) != 0; }, [] { CfgSet(L"bucle", CfgInt(L"bucle", 0) ? L"0" : L"1"); }},
    {L"\xE769", Tr(L"Pausar fondo", L"Pause wallpaper"), Tr(L"Lo deja quieto y libera la memoria hasta que lo reanudes.", L"Keeps it still and frees its memory until you resume."), [] { return P.state == HS_MANUAL; }, [] { if (HWND h = Host()) { SendMessageW(h, WMA_TOGGLE, 0, 0); P.state = (int)SendMessageW(h, WMA_STATUS, 0, 0); } }},
    {L"\xE7E8", Tr(L"Abrir al encender el PC", L"Start with the PC"), Tr(L"Tu fondo estará listo al iniciar sesión, sin abrir ninguna ventana.", L"Your wallpaper is ready when you sign in, with no window."), Autostart, [] { SetAutostart(!Autostart()); }},
    {L"\xE80A", Tr(L"Ocultar iconos", L"Hide icons"), Tr(L"Esconde los iconos del escritorio. No se borra nada.", L"Hides the desktop icons. Nothing is deleted."), IconsHidden, ToggleIcons},
    {L"\xE90E", Tr(L"Esconder barra de tareas", L"Auto-hide taskbar"), Tr(L"La barra aparece al acercar el ratón al borde.", L"The bar shows up when the mouse reaches the edge."), TaskbarAutoHide, [] { SetTaskbarAutoHide(!TaskbarAutoHide()); }},
    {L"\xE708", Tr(L"Modo oscuro", L"Dark mode"), Tr(L"Colores oscuros en Windows y en las aplicaciones compatibles.", L"Dark colours in Windows and compatible apps."), DarkMode, [] { SetDarkMode(!DarkMode()); }},
    {L"\xE790", Tr(L"Color según el fondo", L"Colour from wallpaper"), Tr(L"Windows elige su color principal a partir del fondo.", L"Windows picks its accent colour from the wallpaper."), AutoAccent, [] { SetAutoAccent(!AutoAccent()); }},
    {L"\xE81E", Tr(L"Transparencias", L"Transparency"), Tr(L"Efecto de cristal en menús y ventanas de Windows.", L"Glass effect in Windows menus and windows."), Transparency, [] { SetTransparency(!Transparency()); }},
    {L"\xE916", Tr(L"Animaciones de ventanas", L"Window animations"), Tr(L"Movimiento al abrir, cerrar y minimizar ventanas.", L"Motion when opening, closing and minimising windows."), WindowAnimations, [] { SetWindowAnimations(!WindowAnimations()); }},
    {L"\xEBAA", Tr(L"Parar con batería", L"Stop on battery"), Tr(L"En un portátil sin enchufar, o con el ahorro de batería, no gasta nada.", L"On an unplugged laptop, or with battery saver on, it uses nothing."), [] { return CfgInt(L"bateria", 1) != 0; }, [] { CfgSet(L"bateria", CfgInt(L"bateria", 1) ? L"0" : L"1"); Tell(WMA_RELOAD); }},
    {L"\xE7FC", Tr(L"Parar todo al jugar", L"Stop everything in games"), Tr(L"Con un juego o vídeo a pantalla completa se detienen todas las pantallas.", L"A full-screen game or video stops the wallpaper on every screen."), [] { return CfgInt(L"juego", 1) != 0; }, [] { CfgSet(L"juego", CfgInt(L"juego", 1) ? L"0" : L"1"); Tell(WMA_RELOAD); }},
    {L"\xE8B0", Tr(L"Añadir con clic derecho", L"Add with right click"), Tr(L"En un vídeo o imagen: «Abrir con» o «Mostrar más opciones» y queda puesto.", L"On a video or picture: \"Open with\" or \"Show more options\" and it is set."), ContextMenu, [] { SetContextMenu(!ContextMenu()); }},
    {L"\xE895", Tr(L"Sincronizar pantallas", L"Synchronise screens"), Tr(L"El mismo fondo va a la vez en todas. Apagado, cada una lleva su propio momento.", L"The same wallpaper moves as one on every screen. Off, each keeps its own moment."), Synced, FlipSync},
    {L"\xE8B1", Tr(L"Cambiar en orden aleatorio", L"Change in random order"), Tr(L"El cambio automático y «Siguiente fondo» saltan al azar.", L"Automatic change and \"Next wallpaper\" pick at random."), [] { return CfgInt(L"azar", 0) != 0; }, [] { CfgSet(L"azar", CfgInt(L"azar", 0) ? L"0" : L"1"); }},
    {L"\xE765", Tr(L"Atajos de teclado", L"Keyboard shortcuts"), Tr(L"Win+Alt con P pausa, con N pasa al siguiente, con B vuelve al anterior y con O abre este panel.", L"Win+Alt with P pauses, with N goes to the next, with B goes back and with O opens this panel."), [] { return CfgInt(L"atajos", 0) != 0; }, [] { CfgSet(L"atajos", CfgInt(L"atajos", 0) ? L"0" : L"1"); Tell(WMA_RELOAD); }},
    {L"\xE7F8", Tr(L"Usar como salvapantallas", L"Use as screen saver"), Tr(L"Al dejar el PC quieto, tu fondo animado ocupa toda la pantalla; si es una foto quieta, sale Cosmos. Se va al mover el ratón.", L"When the PC is idle your animated wallpaper fills the screen; with a still picture you get Cosmos. It leaves when you move the mouse."), Saver, [] { bool on = !Saver(); CfgSet(L"salva", on ? L"1" : L"0"); SetSaver(on); }},
    {L"\xE8D6", Tr(L"Reaccionar a la música", L"React to music"), Tr(L"El fondo se mueve con lo que suena en el PC. No usa el micrófono ni guarda nada.", L"The wallpaper moves with whatever the PC is playing. No microphone, nothing is recorded."), [] { return CfgInt(L"musica", 1) != 0; }, [] { CfgSet(L"musica", CfgInt(L"musica", 1) ? L"0" : L"1"); Tune(true); }},
    {L"\xE767", Tr(L"Sonido del vídeo", L"Video sound"), Tr(L"Tus vídeos de fondo se oyen. Al taparlos, el sonido se apaga suavemente.", L"Your video wallpapers can be heard. The sound fades out when they are covered."), SoundOn, [] { PutSound(!SoundOn()); Tune(); SoundSoon(); }},
    {L"\xE74F", Tr(L"Callar si suena otra cosa", L"Mute when something else plays"), Tr(L"Tu música, un vídeo o una llamada tienen siempre prioridad.", L"Your music, a video or a call always come first."), [] { return CfgInt(L"cede", 1) == 1; }, [] { CfgSet(L"cede", CfgInt(L"cede", 1) == 1 ? L"0" : L"1"); Tune(); }},
    {L"\xE962", Tr(L"Responder al ratón", L"Respond to the mouse"), Tr(L"Las escenas y las imágenes con vida se inclinan un poco hacia el puntero.", L"Scenes and living pictures lean slightly towards the pointer."), [] { return CfgInt(L"raton", 1) != 0; }, [] { CfgSet(L"raton", CfgInt(L"raton", 1) ? L"0" : L"1"); Tune(); }},
    {L"\xE8B2", Tr(L"Sonar aunque se tape", L"Keep playing when covered"), Tr(L"El vídeo se sigue oyendo con otras ventanas delante. Gasta un poco más.", L"The video is still heard behind other windows. Uses a little more."), [] { return CfgInt(L"seguir", 0) != 0; }, [] { CfgSet(L"seguir", CfgInt(L"seguir", 0) ? L"0" : L"1"); Tune(); }},
    {L"\xE895", Tr(L"Avisar de versiones nuevas", L"Tell me about new versions"), Tr(L"Lo mira en GitHub unas pocas veces al día. Avisa una sola vez por versión y no envía nada tuyo.", L"Checks GitHub a few times a day. Tells you once per version and sends nothing about you."), [] { return CfgInt(L"avisar", 1) != 0; }, [] { CfgSet(L"avisar", CfgInt(L"avisar", 1) ? L"0" : L"1"); }},
};
static void Toggle(const std::wstring& key, bool on, float right, float cy) {
    Hear({right - 40, cy - 11, right, cy + 11}, on ? Tr(L"activado", L"on") : Tr(L"desactivado", L"off"), CENTER);
    float k = To(key, on ? 1.f : 0.f), st = std::sin(k * 3.1416f); D2D1_RECT_F r{right - 40, cy - 11, right, cy + 11};
    Fill(r, 11, C(0xFFFFFF, .14f)); FillAcc(r, 11, k); P.br->SetColor(Mix(0xC3C8D6, kOn, k)); P.rt->FillRoundedRectangle({{r.left + 4 + 18 * k - 3 * st, cy - 7, r.left + 18 + 18 * k + 3 * st, cy + 7}, 7, 7}, P.br);      // se estira al pasar de un lado a otro
}
// Preguntar a Windows por la barra de tareas o el registro cuesta: lo que se sabe vale medio segundo, o hasta que se pulsa algo.
static std::unordered_map<const void*, std::pair<bool, ULONGLONG>> Known;
static bool Got(const Setting& s) { auto now = GetTickCount64(); auto& k = Known[&s]; if (!k.second || now - k.second > 600) k = {s.get(), now}; return k.first; }
static void Switch(const Setting& s, float right, float cy) { Toggle(std::wstring(L"on") + s.name, Got(s), right, cy); }
static void Row(const Setting& s, float x, float y, float w, float h) {
    D2D1_RECT_F r{x - 8, y, x + w + 8, y + h}; int i = AddHit(r, s.flip); float hot = To(std::wstring(L"fila") + s.name, P.hot == i ? 1.f : 0.f), cy = y + h / 2;
    Fill(r, 8, C(0xFFFFFF, .055f * hot));
    Text(s.icon, P.icon, {x, cy - 10, x + 24, cy + 12}, Mix(Pale ? kLabel : 0xB9C3E6, 0xFFFFFF, hot), CENTER);
    Text(s.name, P.body, {x + 39, cy - 10, x + w - 48, cy + 12}, C(kText)); Switch(s, x + w, cy); FocusRing(i, r, 8);
}
static void Segments(float x, float y, float w, float h, std::vector<const wchar_t*> names, int sel, void (*pick)(int)) {
    float gap = names.size() > 4 && w < 380 ? 5.f : 10.f, in = names.size() > 4 ? 1.f : 4.f, bw = (w - gap * (names.size() - 1)) / names.size();
    for (int k = 0; k < (int)names.size(); k++) {
        D2D1_RECT_F b{x + (bw + gap) * k, y, x + (bw + gap) * k + bw, y + h}; std::wstring n = names[k]; int i = AddHit(b, [pick, k] { pick(k); });
        float on = To(L"on" + n, sel == k ? 1.f : 0.f), hot = To(L"hot" + n, P.hot == i ? 1.f : 0.f);
        Fill(b, 9, C(0xFFFFFF, .075f + .05f * hot)); FillAcc(b, 9, on); Text(n, P.mid, {b.left + in, b.top + h / 2 - 10, b.right - in, b.bottom}, Mix(0xD3D8E8, kOn, on), CENTER); FocusRing(i, b, 9);
    }
}
// Perfiles: un solo botón pone en su sitio lo que más se nota en el consumo.
static const struct { const wchar_t *fps, *saver, *battery, *away; } kProfiles[] = {{L"24", L"1", L"1", L"5"}, {L"30", L"0", L"1", L"0"}, {L"60", L"0", L"0", L"0"}};
static int Profile() { for (int k = 0; k < 3; k++) { auto& p = kProfiles[k]; if (CfgInt(L"fps", 30) == _wtoi(p.fps) && CfgInt(L"ahorro", 0) == _wtoi(p.saver) && CfgInt(L"bateria", 1) == _wtoi(p.battery) && CfgInt(L"ausente", 0) == _wtoi(p.away)) return k; } return -1; }
static void SetProfile(int k) { auto& p = kProfiles[k]; CfgSet(L"fps", p.fps); CfgSet(L"ahorro", p.saver); CfgSet(L"bateria", p.battery); CfgSet(L"ausente", p.away); CfgSet(L"juego", L"1"); Tell(WMA_RELOAD); Repaint(); }
static void Speeds(float x, float y, float w) {
    int fps = CfgInt(L"fps", 30); Segments(x, y, w, 38, {L"24 fps", L"30 fps", L"60 fps"}, fps == 24 ? 0 : fps == 30 ? 1 : fps == 60 ? 2 : -1, [](int k) { CfgSet(L"fps", k == 0 ? L"24" : k == 1 ? L"30" : L"60"); Tell(WMA_RELOAD); for (auto& m : P.mons) if (CfgInt((L"fps_" + m.key).c_str(), 0)) { Say(Tr(L"Alguna pantalla tiene su propia fluidez y manda esa: cámbiala en «Pantallas».", L"A screen has its own smoothness and that one wins: change it in Screens.")); break; } });
}
static void Rotation(float x, float y, float w) {
    int m = CfgInt(L"rotar", 0); Segments(x, y, w, 38, {Tr(L"No", L"Off"), L"5 min", L"15 min", Tr(L"1 hora", L"1 hour"), Tr(L"1 día", L"1 day")}, m == 0 ? 0 : m == 5 ? 1 : m == 15 ? 2 : m == 60 ? 3 : 4,
        [](int k) { CfgSet(L"rotado", std::to_wstring(Minutes())); CfgSet(L"rotar", k == 0 ? L"0" : k == 1 ? L"5" : k == 2 ? L"15" : k == 3 ? L"60" : L"1440"); Tell(WMA_RELOAD); });
}
// Deslizador: se arrastra, se pulsa en cualquier punto o se mueve con las flechas.
static void Slider(const std::wstring& name, const std::wstring& value, float x, float y, float w, float at, bool middle, std::function<void(float)> set) {
    D2D1_RECT_F r{x, y + 24, x + w, y + 48}; int i = AddHit({x - 8, y + 20, x + w + 8, y + 52}, [] {}); P.hits[i].drag = std::move(set); P.hits[i].at = at; float hot = To(L"desl" + name, P.hot == i ? 1.f : 0.f), cy = y + 36, cx = x + w * at, from = middle ? x + w / 2 : x;
    Text(name, P.body, {x, y, x + w - 60, y + 22}, C(kText)); Text(value, P.body, {x + w - 90, y, x + w, y + 22}, C(kDim), RIGHT); Fill({r.left, cy - 2.5f, r.right, cy + 2.5f}, 2.5f, C(0xFFFFFF, .13f)); if (std::abs(cx - from) > 1) FillAcc({std::min(from, cx), cy - 2.5f, std::max(from, cx), cy + 2.5f}, 2.5f);
    P.br->SetColor(C(0xFFFFFF)); P.rt->FillEllipse({{cx, cy}, 7.5f + hot, 7.5f + hot}, P.br); FocusRing(i, {x - 5, cy - 11, x + w + 5, cy + 11}, 9);
}
static void TextLine(D2D1_RECT_F e, float pad) {      // el texto que se está escribiendo, con su cursor
    float to = Width(P.text.substr(0, P.caret), P.mid), shift = std::max(0.f, to - (e.right - e.left - pad - 12)), x = e.left + pad, cy = (e.top + e.bottom) / 2;
    P.rt->PushAxisAlignedClip({e.left + pad - 2, e.top, e.right - 4, e.bottom}, D2D1_ANTIALIAS_MODE_ALIASED); if (P.all && !P.text.empty()) Fill({x - 1 - shift, cy - 10, x + 1 - shift + Width(P.text, P.mid), cy + 10}, 3, C(kAcc, .6f));
    Text(P.text, P.mid, {x - shift, cy - 10, x + 2000, cy + 12}, C(kText)); if (!P.all) Fill({x - shift + to, cy - 9, x + 1.5f - shift + to, cy + 9}, 0, C(0xFFFFFF)); P.rt->PopAxisAlignedClip();
}
static void Field(const std::wstring& key, const wchar_t* hint, const wchar_t* icon, D2D1_RECT_F b) {
    bool on = P.edit == key; int i = AddHit(b, [key] { StartField(key); P.inBox = true; P.all = false; P.caret = P.text.size(); }); float hot = To(L"campo" + key, P.hot == i ? 1.f : 0.f), pad = icon ? 36.f : 12.f, cy = (b.top + b.bottom) / 2;
    Fill(b, 9, C(0x000000, .28f)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 9, on ? C(kAcc) : C(0xFFFFFF, .10f + .10f * hot), on ? 1.6f : 1); if (icon) Text(icon, P.iconS, {b.left + 10, cy - 7, b.left + 30, cy + 10}, C(kLabel), CENTER);
    auto& t = P.field[key]; if (on && !(P.text.empty() && hint)) TextLine(b, pad); else if (on) { Text(hint, P.body, {b.left + pad + 3, cy - 10, b.right - 6, cy + 12}, C(kDim, .7f)); TextLine(b, pad); } else Text(t.empty() ? hint : t, t.empty() ? P.body : P.mid, {b.left + pad, cy - 10, b.right - 6, cy + 12}, t.empty() ? C(kDim, .8f) : C(kText)); FocusRing(i, b, 9);
}
static void ShowMenu();
// Una fila de opciones redondas; las que no caben se guardan en «Más».
static void MoreChips(float x, float y, float end, const std::vector<std::wstring>& names, int sel, const wchar_t* tag, std::function<void(int)> pick, std::function<void(int)> alt = nullptr, int own = 99, const wchar_t* theirs = nullptr) {      // own, theirs: a partir de cuál son otra cosa, y su nombre
    int k = 0, n = (int)names.size(); for (; k < n; k++) { float w = Width(names[k], P.body) + 26; if (x + w > end - (k + 1 < n ? 84 : 0) && k) break; D2D1_RECT_F b{x, y, x + w, y + 32}; auto id = tag + std::to_wstring(k); int i = AddHit(b, [pick, k] { pick(k); }, false, alt ? std::function<void()>([alt, k] { alt(k); }) : nullptr); float on = To(L"on" + id, sel == k ? 1.f : 0.f); Fill(b, 16, C(0xFFFFFF, .06f + .05f * To(L"hot" + id, P.hot == i ? 1.f : 0.f))); FillAcc(b, 16, on); Text(names[k], P.body, {x, y + 6, x + w, y + 30}, Mix(0xC3CADE, kOn, on), CENTER); FocusRing(i, b, 16); x += w + 8; }
    if (k >= n) return; auto t = sel >= k ? names[sel] : std::wstring(k >= own && theirs ? theirs : Tr(L"Más", L"More")); float w = Width(t, P.body) + 44; D2D1_RECT_F b{x, y, x + w, y + 32}; int i = AddHit(b, [b, k, names, pick, sel] { P.menu.clear(); for (int q = k; q < (int)names.size(); q++) P.menu.push_back({sel == q ? L"\xE73E" : L"", names[q], [q, pick] { pick(q); }}); ShowMenu(); P.menuAt = {b.left, b.bottom + 4}; }, false, alt && sel >= k ? std::function<void()>([alt, sel] { alt(sel); }) : nullptr);
    bool on = sel >= k; if (on) FillAcc(b, 16); else Fill(b, 16, C(0xFFFFFF, P.hot == i ? .11f : .06f)); Text(t, P.body, {x + 13, y + 6, x + w, y + 30}, C(on ? kOn : 0xC3CADE)); Text(L"\xE70D", P.iconS, {b.right - 26, y + 11, b.right - 8, b.bottom}, C(on ? kOn : kLabel), CENTER); FocusRing(i, b, 16);
}
static bool Match(const std::wstring& text, const std::wstring& find) {      // sin distinguir mayúsculas ni acentos
    return find.empty() || FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | LINGUISTIC_IGNORECASE | LINGUISTIC_IGNOREDIACRITIC, text.c_str(), (int)text.size(), find.c_str(), (int)find.size(), nullptr, nullptr, nullptr, 0) >= 0;
}

static bool Button(const wchar_t* icon, const std::wstring& label, D2D1_RECT_F b, bool accent, std::function<void()> act, bool scrolls = false) {
    int i = AddHit(b, std::move(act), scrolls); float hot = To(L"boton" + label, P.hot == i ? 1.f : 0.f), down = To(L"pulsa" + label, P.hot == i && P.press ? 1.f : 0.f), tw = label.empty() ? -8 : Width(label, P.mid); b = {b.left + down, b.top + down, b.right - down, b.bottom - down}; float x = (b.left + b.right - tw - 28) / 2, cy = (b.top + b.bottom) / 2;
    if (accent) { if (hot > .02f) for (int g = 4; g > 0; g--) Stroke({b.left - g * 1.6f, b.top - g * 1.6f + 1, b.right + g * 1.6f, b.bottom + g * 1.6f + 1}, 9.f + g * 1.6f, C(kAcc, .10f * hot), 2.4f); FillAcc(b, 9); Fill({b.left, b.top, b.right, b.bottom}, 9, C(0xFFFFFF, .10f * hot)); } else { Fill(b, 9, C(0xFFFFFF, .075f + .075f * hot)); }
    Text(icon, P.icon, {x - 2, cy - 10, x + 20, cy + 12}, accent ? C(kOn) : Mix(kLabel, 0xFFFFFF, hot), CENTER); if (!label.empty()) Text(label, P.mid, {x + 28, cy - 10, b.right, cy + 12}, C(accent ? kOn : kText)); FocusRing(i, b, 9);
    return P.hot == i;
}

static const wchar_t* StateText(int s) {
    switch (s) {
    case HS_STATIC:  return Tr(L"Imagen fija", L"Still image");
    case HS_PLAYING: return Tr(L"Animado", L"Playing");
    case HS_PAUSED:  return Tr(L"En reposo", L"Resting");
    case HS_ASLEEP:  return Tr(L"Dormido", L"Asleep");
    case HS_MANUAL:  return Tr(L"Pausado", L"Paused");
    case HS_BATTERY: return Tr(L"En reposo por batería", L"Resting on battery");
    case HS_RULE:    return Tr(L"En reposo por un programa", L"Resting because of an app");
    case HS_ERROR:   return Tr(L"Detenido por un fallo", L"Stopped by an error");
    }
    return Tr(L"Programa cerrado", L"App closed");
}

// ---------- Menú de una tarjeta ----------
static void ShowMenu() {
    P.menuIn = {}; P.menuAt = P.mouse; if (P.keys && P.focus >= 0 && P.focus < (int)P.hits.size()) { auto& f = P.hits[P.focus].r; P.menuAt = {f.left + 30, f.top + 30}; }
    P.focus = 1; P.hot = -1; P.anim[L"menu"] = 0; Repaint();
}
static void Live(const std::wstring& id) { CfgPut(L"vida", id, CfgIn(L"vida", id).empty() ? L"1" : nullptr); if (P.live.count(L"portada")) StageLookNow(P.live[L"portada"].s); Refresh(); Later(); }
static void OnLock(const std::wstring& id); static void Share(const std::wstring& id); static void Film(const std::wstring& id); static void EditWith(const std::wstring& id);
static void ToFile(const std::wstring& id) {      // para pasarla a otra persona: con abrirla en este programa basta
    Com<IFileSaveDialog> d; if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(d.put())))) return; COMDLG_FILTERSPEC f[] = {{APP_NAME, L"*.crea"}}; d->SetFileTypes(1, f); d->SetDefaultExtension(L"crea"); d->SetFileName(id.substr(7).c_str()); if (FAILED(d->Show(P.wnd))) return;
    Com<IShellItem> s; LPWSTR w; if (FAILED(d->GetResult(s.put())) || FAILED(s->GetDisplayName(SIGDN_FILESYSPATH, &w))) return; bool ok = CopyFileW(CreationPath(id.substr(7)).c_str(), w, FALSE); CoTaskMemFree(w); Say(ok ? Tr(L"Guardada. Quien la abra con este programa la tendrá igual.", L"Saved. Anyone who opens it with this app gets the same.") : Tr(L"No se pudo guardar ahí.", L"It could not be saved there."));
}
static void Customise(const std::wstring& id);
// ---------- Listas ----------
static std::wstring NewList() { for (int k = 1;; k++) { auto n = Tr(L"Lista ", L"List ") + std::to_wstring(k); if (CfgIn(L"listas", n).empty()) { CfgPut(L"listas", n, L"|"); return n; } } }
static void NameList(const std::wstring& name) { P.naming = name; P.field[L"#lista"] = name; StartField(L"#lista"); }
static void ListsFor(const std::vector<std::wstring>& ids) {      // a qué listas pertenecen uno o varios fondos
    auto at = P.menuAt; P.menu.clear(); auto all = [ids](const std::wstring& n) { return std::all_of(ids.begin(), ids.end(), [&](auto& id) { return InList(n, id); }); };
    for (auto& n : CfgKeys(L"listas")) P.menu.push_back({all(n) ? L"\xE73E" : L"\xE8FD", n, [n, ids, all] { bool in = all(n); for (auto& id : ids) if (InList(n, id) == in) ListFlip(n, id); P.chosen.clear(); Say((in ? Tr(L"Quitado de «", L"Removed from \"") : Tr(L"Añadido a «", L"Added to \"")) + n + Tr(L"».", L"\".")); }});
    P.menu.push_back({L"\xE710", ids.size() > 1 ? Tr(L"Lista nueva con estos fondos", L"New list with these wallpapers") : Tr(L"Lista nueva con este fondo", L"New list with this wallpaper"), [ids] { auto n = NewList(); for (auto& id : ids) ListFlip(n, id); P.chosen.clear(); P.page = PAGE_HOME; auto all = CfgKeys(L"listas"); P.show = 6 + int(std::find(all.begin(), all.end(), n) - all.begin()); P.scroll = 0; NameList(n); }}); ShowMenu(); P.menuAt = at;
}
static void ListMenu(const std::wstring& n) {
    P.menu.clear(); bool used = CfgInt(L"rotar", 0) && CfgGet(L"lista", L"") == n; P.menu.push_back({used ? L"\xE73E" : L"\xE8B1", Tr(L"Ir cambiando entre estos fondos", L"Keep changing among these wallpapers"), [n, used] { CfgSet(L"lista", used ? L"" : n); if (used) CfgSet(L"rotar", L"0"); if (!used && !CfgInt(L"rotar", 0)) CfgSet(L"rotar", L"60"); CfgSet(L"rotado", std::to_wstring(Minutes())); Tell(WMA_RELOAD); if (!used) { if (HANDLE h = Launch(L"--siguiente")) CloseHandle(h); Say(Tr(L"Hecho. Cada cuánto cambia se elige en Ajustes.", L"Done. Choose how often in Settings.")); } }});
    for (int k = 0; k < 2; k++) P.menu.push_back({k ? L"\xE708" : L"\xE706", k ? Tr(L"Usar de noche", L"Use at night") : Tr(L"Usar de día", L"Use by day"), [n, k] { CfgSet(k ? L"fondo_noche" : L"fondo_dia", L"lista:" + n); if (!CfgInt(L"horario", 0)) CfgSet(L"horario", L"1"); CfgSet(L"turno", L""); Tell(WMA_RELOAD); Say(Tr(L"Hecho. Las horas se cambian en Ajustes.", L"Done. Change the hours in Settings.")); }});
    P.menu.push_back({L"\xE70F", Tr(L"Cambiar nombre", L"Rename"), [n] { NameList(n); }}); P.menu.push_back({L"\xE74D", Tr(L"Borrar la lista (no los fondos)", L"Delete the list (not the wallpapers)"), [n] { CfgPut(L"listas", n, nullptr); if (CfgGet(L"lista", L"") == n) CfgSet(L"lista", L""); for (auto k : {L"fondo_dia", L"fondo_noche"}) if (CfgGet(k, L"") == L"lista:" + n) CfgPut(L"fondo", k, nullptr); P.show = 0; }}); ShowMenu();
}
static void RenameList(std::wstring t) {
    std::wstring c; for (auto x : t) if (!wcschr(L"=[]|;\t", x) && x >= 32) c += x; while (!c.empty() && c.back() == L' ') c.pop_back(); while (!c.empty() && c[0] == L' ') c.erase(0, 1); c = c.substr(0, 30); auto was = std::exchange(P.naming, L""); if (was.empty() || c.empty() || c == was) return;
    if (!CfgIn(L"listas", c).empty()) { Say(Tr(L"Ya hay una lista con ese nombre.", L"There is already a list with that name.")); return; } auto v = CfgIn(L"listas", was); CfgPut(L"listas", was, nullptr); CfgPut(L"listas", c, v.c_str()); for (auto k : {L"fondo_dia", L"fondo_noche"}) if (CfgGet(k, L"") == L"lista:" + was) CfgSet(k, L"lista:" + c); if (CfgGet(L"lista", L"") == was) CfgSet(L"lista", c); auto all = CfgKeys(L"listas"); P.show = 6 + int(std::find(all.begin(), all.end(), c) - all.begin());
}
static std::wstring Num(float v, const wchar_t* f); static std::wstring Weight(ULONGLONG b);
static void Details(const std::wstring& id) {      // lo que Windows ya sabe del archivo, sin abrirlo entero
    auto n = id.substr(id.find(L':') + 1), file = id[0] == L'v' ? VideoPath(n) : IsCreation(id) ? CreationPath(n) : IsPicture(id) ? LibraryDir() + n : std::wstring(); std::wstring r = TitleOf(id) + L"\n\n" + Tr(L"Tipo: ", L"Type: ") + (id[0] == L'v' ? Tr(L"vídeo", L"video") : IsCreation(id) ? Tr(L"creación de Light Creator", L"Light Creator creation") : IsPicture(id) ? Tr(L"imagen", L"picture") : Tr(L"escena incluida, se dibuja en directo", L"built-in scene, drawn live"));
    auto named = (decltype(&PSGetPropertyKeyFromName))(void*)GetProcAddress(LoadLibraryExW(L"propsys.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), "PSGetPropertyKeyFromName"); if (Com<IPropertyStore> ps; named && !file.empty() && SUCCEEDED(SHGetPropertyStoreFromParsingName(file.c_str(), nullptr, GPS_BESTEFFORT, IID_PPV_ARGS(ps.put())))) {
        auto num = [&](const wchar_t* key) { PROPERTYKEY k; PROPVARIANT v; PropVariantInit(&v); ULONGLONG x = 0; if (SUCCEEDED(named(key, &k)) && SUCCEEDED(ps->GetValue(k, &v))) x = v.vt == VT_UI8 ? v.uhVal.QuadPart : v.vt == VT_UI4 ? v.ulVal : 0; PropVariantClear(&v); return x; }; bool vid = id[0] == L'v'; auto w = num(vid ? L"System.Video.FrameWidth" : L"System.Image.HorizontalSize"), h = num(vid ? L"System.Video.FrameHeight" : L"System.Image.VerticalSize"), t = vid ? num(L"System.Media.Duration") : 0, f = vid ? num(L"System.Video.FrameRate") : 0;
        if (w && h) r += Tr(L"\nTamaño: ", L"\nSize: ") + std::to_wstring(w) + L" × " + std::to_wstring(h); if (t) r += Tr(L"\nDuración: ", L"\nLength: ") + Num(float(t / 1e7), L"%.1f") + L" s"; if (f) r += Tr(L"\nImágenes por segundo: ", L"\nFrames per second: ") + std::to_wstring((f + 500) / 1000);
    }
    if (WIN32_FILE_ATTRIBUTE_DATA a; !file.empty() && GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &a)) r += Tr(L"\nPesa: ", L"\nWeight: ") + Weight(ULONGLONG(a.nFileSizeHigh) << 32 | a.nFileSizeLow); if (auto by = CfgIn(L"autores", id); !by.empty()) r += Tr(L"\nAutor y licencia: ", L"\nAuthor and licence: ") + by; if (!file.empty()) r += Tr(L"\n\nEstá en:\n", L"\n\nLocated in:\n") + file;
    MessageBoxW(P.wnd, r.c_str(), Tr(L"Detalles", L"Details"), MB_OK);
}
static void MoreMenu(const std::wstring& id) {      // lo que se usa de vez en cuando
    auto at = P.menuAt; P.menu.clear(); auto add = [](const wchar_t* icon, std::wstring label, std::function<void()> f) { P.menu.push_back({icon, std::move(label), std::move(f)}); };
    for (int n = 0; n < 2; n++) { auto key = n ? L"fondo_noche" : L"fondo_dia"; bool on = CfgInt(L"horario", 0) && CfgGet(key, L"") == id; if (on) continue;
        add(n ? L"\xE708" : L"\xE706", n ? Tr(L"Usar de noche", L"Use at night") : Tr(L"Usar de día", L"Use by day"), [id, key] { CfgSet(key, id); CfgSet(L"horario", L"1"); CfgSet(L"turno", L""); Tell(WMA_RELOAD); Say(Tr(L"Hecho. Las horas se cambian en Ajustes.", L"Done. Change the hours in Settings.")); }); }
    if (id != L"original") add(L"\xE72E", Tr(L"Poner en la pantalla de bloqueo", L"Set on the lock screen"), [id] { OnLock(id); });
    if (id != L"original") add(L"\xE714", Tr(L"Guardar como vídeo MP4…", L"Save as MP4 video…"), [id] { Film(id); });
    if (IsCreation(id)) add(L"\xE74E", Tr(L"Guardar en un archivo", L"Save to a file"), [id] { ToFile(id); });
    if (id[0] != L'e' && id != L"original") add(L"\xE8B7", Tr(L"Abrir su carpeta", L"Open its folder"), [id] { auto f = IsCreation(id) ? CreationPath(id.substr(7)) : id[0] == L'v' ? VideoPath(id.substr(6)) : PosterPath(id, 0, 0); ShellExecuteW(P.wnd, nullptr, L"explorer.exe", (L"/select,\"" + f + L"\"").c_str(), nullptr, SW_SHOW); });
    if (id != L"original") add(L"\xE946", Tr(L"Detalles", L"Details"), [id] { Details(id); });
    ShowMenu(); P.menuAt = at;
}
static void OpenMenu(const std::wstring& id) {
    EndEdit(true); P.menu.clear(); auto add = [](const wchar_t* icon, std::wstring label, std::function<void()> f) { P.menu.push_back({icon, std::move(label), std::move(f)}); };
    if (Many()) {
        add(L"\xE7F4", Tr(L"Poner en todas las pantallas", L"Set on every screen"), [id] { Use(id, -1); });
        for (int k = 0; k < (int)P.mons.size(); k++) add(L"\xE7F4", Tr(L"Poner en la pantalla ", L"Set on screen ") + std::to_wstring(k + 1), [id, k] { Use(id, k); });
    } else add(L"\xE7F4", Tr(L"Poner este fondo", L"Set this wallpaper"), [id] { Use(id); });
    if (id != L"original") add(L"\xE771", Tr(L"Personalizar", L"Customise"), [id] { Customise(id); });
    bool fav = !CfgIn(L"favoritos", id).empty(); add(fav ? L"\xE735" : L"\xE734", fav ? Tr(L"Quitar de favoritos", L"Remove from favourites") : Tr(L"Añadir a favoritos", L"Add to favourites"), [id] { Favorite(id); });
    if (id != L"original") add(L"\xE8FD", Tr(L"Listas", L"Lists"), [id] { ListsFor({id}); });
    if (id != L"original") add(L"\xE70F", Tr(L"Cambiar nombre", L"Rename"), [id] { StartEdit(id); });
    if (IsCreation(id)) add(L"\xE790", Tr(L"Editar en Light Creator", L"Edit in Light Creator"), [id] { EditWith(id); }); else if (id != L"original" && (id[0] != L'e' || OpenScene(id.substr(7)))) add(L"\xE790", Tr(L"Usar en Light Creator", L"Use in Light Creator"), [id] { EditWith(id); });
    if (IsPicture(id)) { bool on = !CfgIn(L"vida", id).empty(); add(L"\xE945", on ? Tr(L"Dejarla quieta", L"Keep it still") : Tr(L"Dar vida a la imagen", L"Bring the picture to life"), [id] { Live(id); }); }
    if (id != L"original") add(L"\xE762", Tr(L"Elegir varios", L"Select several"), [id] { Choose(id); });
    if (id.rfind(L"video:", 0) == 0 || IsPicture(id) || IsCreation(id)) {
        if (CfgIn(L"autores", id).empty()) add(L"\xE72D", Tr(L"Compartir en la galería", L"Share in the gallery"), [id] { Share(id); });
        add(L"\xE74D", Tr(L"Enviar a la papelera", L"Send to recycle bin"), [id] { Remove({id}); });
    }
    add(L"\xE712", Tr(L"Más opciones", L"More options"), [id] { MoreMenu(id); });
    ShowMenu();
}
static void DrawMenu() {
    P.hits.clear(); AddHit({0, 0, P.w, P.h}, [] { P.menu.clear(); }); int n = (int)P.menu.size(), rows = std::max(1, std::min(n, int((P.h - 40) / 34))), cols = (n + rows - 1) / rows; if (cols > 1) rows = (n + cols - 1) / cols; float cw = 0, h = 14 + 34.f * rows, k = To(L"menu", 1); for (auto& m : P.menu) cw = std::max(cw, Width(m.label, P.body) + 62); cw = std::min(cw, (P.w - 40) / cols);
    float w = cw * cols + 14, x = std::max(8.f, std::min(P.menuAt.x, P.w - w - 10)), y = std::max(8.f, std::min(P.menuAt.y, P.h - h - 10)) - (1 - k) * 8; D2D1_RECT_F b{x, y, x + w, y + h}; for (int g = 7; g > 0; g--) Stroke({b.left - g, b.top - g + 3, b.right + g, b.bottom + g + 3}, 12.f + g, Raw(0, .07f * k), 2); Fill(b, 12, C(Blend(kInk, 0xFFFFFF, .09f), k)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 12, C(0xFFFFFF, .10f * k), 1);
    for (int i = 0; i < n; i++) { D2D1_RECT_F r{x + 7 + cw * (i / rows), y + 7 + 34 * (i % rows), x + 7 + cw * (i / rows + 1), y + 41 + 34 * (i % rows)}; auto act = P.menu[i].act; int q = AddHit(r, [act] { P.menu.clear(); act(); }); float hot = P.hot == q || (P.keys && P.focus == q) ? 1.f : 0.f; if (hot > 0) FillAcc(r, 7, k); Text(P.menu[i].icon, P.iconS, {r.left + 8, r.top + 9, r.left + 28, r.bottom}, C(hot > 0 ? kOn : kLabel, k), CENTER); Text(P.menu[i].label, P.body, {r.left + 36, r.top + 7, r.right - 4, r.bottom}, C(hot > 0 ? kOn : kText, k)); }
}

// ---------- Pantallas ----------
static ID2D1Bitmap* ThumbOf(const std::wstring& id) { for (auto& i : P.items) if (i.id == id) { Thumb(i); return i.thumb; } return nullptr; }
static void Picture(ID2D1Bitmap* b, D2D1_RECT_F box, D2D1_RECT_F clip, float rad) { Pic(b, box, clip, rad); }
static void Map(D2D1_RECT_F b, bool page) {      // plano a escala, colocado como en tu mesa
    RECT a = Bounds(P.mons); float aw = float(a.right - a.left), ah = float(a.bottom - a.top), z = std::min((b.right - b.left) / aw, (b.bottom - b.top) / ah), ox = (b.left + b.right - aw * z) / 2, oy = (b.top + b.bottom - ah * z) / 2; int lay = Many() ? Layout() : LAY_SAME;
    D2D1_RECT_F whole{ox, oy, ox + aw * z, oy + ah * z}; float rad = page ? 9.f : 5.f, dot = page ? 17.f : 11.f;
    for (int k = 0; k < (int)P.mons.size(); k++) {
        auto& m = P.mons[k].rc; float g = page ? 3.f : 1.5f; D2D1_RECT_F q{ox + (m.left - a.left) * z + g, oy + (m.top - a.top) * z + g, ox + (m.right - a.left) * z - g, oy + (m.bottom - a.top) * z - g};
        int i = page ? AddHit(q, [k] { P.target = k; }) : AddHit(q, [k] { if (Layout() != LAY_EACH) SetLayout(LAY_EACH); P.target = k; Sync(); }); float hot = To((page ? L"plano" : L"mon") + std::to_wstring(k), P.hot == i ? 1.f : 0.f);
        Fill(q, rad, C(0xFFFFFF, .05f)); Picture(ThumbOf(P.on[k]), lay == LAY_SPAN ? whole : q, q, rad); bool on = k == P.target && (page || lay == LAY_EACH); Stroke(q, rad, on ? C(kGlow) : C(0xFFFFFF, .25f + .4f * hot), on ? 2.6f : 1);
        float cx = (q.left + q.right) / 2, cy = (q.top + q.bottom) / 2; P.br->SetColor(on ? C(kAcc) : C(kInk, .78f)); P.rt->FillEllipse({{cx, cy}, dot, dot}, P.br); Text(std::to_wstring(k + 1), page ? P.head : P.small_, {cx - dot, cy - (page ? 12 : 8), cx + dot, cy + dot}, C(0xFFFFFF), CENTER); FocusRing(i, q, rad);
    }
}
static float Screens(float l, float r, float y) {
    D2D1_RECT_F b{l, y, r, y + 104}; Fill(b, 14, C(0xFFFFFF, .04f)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 14, C(0xFFFFFF, .06f), 1);
    float mw = std::min(250.f, (r - l) * .36f); int lay = Layout(); Map({l + 14, y + 12, l + 14 + mw, y + 92}, false);
    float x = l + mw + 34, w = r - 16 - x; Segments(x, y + 14, w, 34, {Tr(L"El mismo", L"Same"), Tr(L"Uno en cada una", L"One each"), Tr(L"Unir pantallas", L"Span")}, lay, SetLayout);
    if (lay == LAY_SPAN) Text(Tr(L"Un solo fondo repartido entre todas, sin cortes.", L"One wallpaper across all of them, seamlessly."), P.small_, {x, y + 66, x + w, y + 86}, C(kDim));
    else Row(kSettings[13], x, y + 56, w, 36);
    return 118;
}

// ---------- Página Pantallas ----------
static void Box(D2D1_RECT_F b, float hot = 0) { Fill(b, 14, C(0xFFFFFF, .05f + .035f * hot)); }
static void Header(float x, const wchar_t* title, const wchar_t* sub, float right = 1e4f); static void Mini(const wchar_t* icon, const wchar_t* key, D2D1_RECT_F b, bool on, std::function<void()> act);
static bool Moves(const std::wstring& id);
static void ScreensPage(float slide) {
    float l = kNav + kPad, r = P.w - kPad, top = kTop + 78, bottom = P.h - 14; bool many = Many(); int lay = many ? Layout() : LAY_SAME;
    Header(l, Tr(L"Pantallas", L"Screens"), (many ? std::to_wstring(P.mons.size()) + Tr(L" pantallas detectadas. Si conectas otra, aparece aquí sola.", L" screens detected. Plug in another and it shows up by itself.") : std::wstring(Tr(L"1 pantalla detectada. Si conectas otra, aparece aquí sola.", L"1 screen detected. Plug in another and it shows up by itself."))).c_str(), r - 180);
    Button(L"\xE7B5", Tr(L"Identificar", L"Identify"), {r - 160, kTop + 12, r, kTop + 50}, false, Identify);
    float need = many ? 540.f : 484.f; P.maxScroll = std::max(0.f, need - (bottom - top)); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); float y0 = top - To(L"desplaza", P.scroll) + slide;
    P.clipTop = top - 6; P.clipBottom = bottom; P.rt->PushAxisAlignedClip({l - 10, top - 6, r + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); size_t first = P.hits.size();

    // Izquierda: plano y reparto
    float lw = (r - l) * .42f, y = y0; D2D1_RECT_F mb{l, y, l + lw, y + 214}; Box(mb); Map({l + 18, y + 18, l + lw - 18, y + 176}, true);
    Text(many ? Tr(L"Haz clic en una pantalla para ajustarla", L"Click a screen to adjust it") : Tr(L"Esta es tu pantalla", L"This is your screen"), P.small_, {l, y + 186, l + lw, y + 206}, C(kDim), CENTER); y += 226;
    if (many) {
        struct { const wchar_t *icon, *name, *help; } way[] = {{L"\xE8C8", Tr(L"El mismo en todas", L"Same on all"), Tr(L"Cada una lo muestra completo", L"Each one shows it in full")}, {L"\xE7F4", Tr(L"Uno en cada una", L"One on each"), Tr(L"Eliges un fondo distinto por pantalla", L"Pick a different wallpaper per screen")}, {L"\xE740", Tr(L"Unir pantallas", L"Span"), Tr(L"Un solo fondo repartido entre todas", L"One wallpaper across all of them")}};
        for (int k = 0; k < 3; k++, y += 68) {
            D2D1_RECT_F b{l, y, l + lw, y + 60}; int i = AddHit(b, [k] { SetLayout(k); }); float hot = To(L"modo" + std::to_wstring(k), P.hot == i ? 1.f : 0.f), on = To(L"modoon" + std::to_wstring(k), lay == k ? 1.f : 0.f); Box(b, hot); if (on > 0) { Fill(b, 14, C(kPicked, .6f * on)); Stroke({b.left + 1, b.top + 1, b.right - 1, b.bottom - 1}, 13, C(kAcc, on), 2); }
            Text(way[k].icon, P.icon, {l + 16, y + 20, l + 42, y + 44}, Mix(kLabel, 0xFFFFFF, on), CENTER); Text(way[k].name, P.mid, {l + 58, y + 10, b.right - 40, y + 32}, C(kText)); Text(way[k].help, P.wrap, {l + 58, y + 32, b.right - 20, y + 52}, C(kDim)); FocusRing(i, b, 14);
            P.rt->DrawEllipse({{b.right - 24, y + 30}, 8, 8}, (P.br->SetColor(Mix(0x5A6484, 0xFFFFFF, on)), P.br), 1.6f); if (on > .05f) P.rt->FillEllipse({{b.right - 24, y + 30}, 4.5f * on, 4.5f * on}, P.br);
        }
        D2D1_RECT_F b{l, y + 4, l + lw, y + 74}; int i = AddHit(b, FlipSync); float hot = To(L"sincaja", P.hot == i ? 1.f : 0.f); Box(b, hot); Text(L"\xE895", P.icon, {l + 16, y + 28, l + 42, y + 52}, C(kLabel), CENTER);
        Text(Tr(L"Sincronizar", L"Synchronise"), P.mid, {l + 58, y + 17, b.right - 70, y + 38}, C(kText)); Text(lay == LAY_SPAN ? Tr(L"Unidas van siempre a la par", L"Spanned screens always move as one") : Synced() ? Tr(L"Todas van exactamente a la par", L"All move exactly together") : Tr(L"Cada una lleva su propio momento", L"Each keeps its own moment"), P.wrap, {l + 58, y + 38, b.right - 66, y + 60}, C(kDim));
        Toggle(L"sincpag", Synced() || lay == LAY_SPAN, b.right - 16, y + 39); FocusRing(i, b, 14);
    } else {
        D2D1_RECT_F b{l, y, l + lw, y + 116}; Box(b); Text(Tr(L"¿Tienes más pantallas?", L"More screens?"), P.mid, {l + 20, y + 16, b.right - 16, y + 38}, C(kText));
        Text(Tr(L"Conéctalas y listo: se detectan solas. Podrás poner el mismo fondo, uno distinto en cada una o unirlas en una sola imagen.", L"Just plug them in: they are detected by themselves. You can use the same wallpaper, a different one on each, or join them into a single picture."), P.wrap, {l + 20, y + 42, b.right - 18, b.bottom - 8}, C(kDim));
    }

    // Derecha: todo lo de la pantalla elegida
    int t = P.target; auto& m = P.mons[t]; auto o = OptionsOf(m); auto id = P.on[t]; bool moves = Moves(id), framed = id.rfind(L"video:", 0) == 0 || IsPicture(id); float x = l + lw + 16, w = r - x - 48, cr = r - 24, sw = std::min(312.f, w * .58f); y = y0;
    Box({x, y, r, y + (many ? 526.f : 470.f)}); x += 24;
    std::wstring name = P.names[t], hz = std::to_wstring(int(m.hz + .5)); Text(Tr(L"Pantalla ", L"Screen ") + std::to_wstring(t + 1) + (name.empty() ? L"" : L" · " + name), P.head, {x, y + 18, cr, y + 42}, C(kText));
    Text(std::to_wstring(m.rc.right - m.rc.left) + L" × " + std::to_wstring(m.rc.bottom - m.rc.top) + L" · " + hz + L" Hz" + (m.primary && many ? Tr(L" · Principal", L" · Main") : L""), P.wrap, {x, y + 43, cr, y + 63}, C(kDim)); y += 72;
    auto row = [&](const wchar_t* title, const std::wstring& help) { Line(x, y, cr); Text(title, P.mid, {x, y + 12, cr - sw - 14, y + 33}, C(kText)); Text(help, P.wrap, {x, y + 33, cr - sw - 10, y + 52}, C(kDim)); float at = y + 13; y += 64; return at; };
    float at = row(Tr(L"Fondo", L"Wallpaper"), TitleOf(id)); D2D1_RECT_F pic{cr - sw, at - 4, cr - sw + 78, at + 40}; Fill(pic, 7, C(0xFFFFFF, .05f)); Picture(ThumbOf(id), pic, pic, 7);
    Button(L"\xE8B9", Tr(L"Cambiar", L"Change"), {cr - 130, at, cr, at + 38}, false, [] { P.page = PAGE_HOME; P.scroll = 0; P.anim[L"desplaza"] = 0; P.anim[L"pagina"] = 0; });
    at = row(Tr(L"Animar aquí", L"Animate here"), o.still ? Tr(L"Imagen fija: consumo cero", L"Still image: zero usage") : Tr(L"Apágalo para dejarla quieta", L"Turn off to keep it still")); { D2D1_RECT_F b{cr - 60, at, cr + 4, at + 38}; int i = AddHit(b, [] { SetOpt(L"quieta_", OptionsOf(P.mons[P.target]).still ? 0 : 1); }); Toggle(L"quieta", !o.still, cr, at + 19); FocusRing(i, b, 10); }
    if (lay == LAY_SPAN || !framed) { at = row(Tr(L"Encuadre", L"Framing"), Tr(L"Cómo se adapta a la pantalla", L"How it fits the screen")); Text(lay == LAY_SPAN ? Tr(L"Se reparte entre todas", L"Shared by all screens") : Tr(L"Se adapta solo a esta pantalla", L"Fits this screen by itself"), P.body, {cr - sw, at + 9, cr, at + 32}, C(kDim), RIGHT); }
    else { const wchar_t* tip[] = {Tr(L"Entera, con los lados difuminados", L"Whole, with blurred sides"), Tr(L"Llena; se ve el principio", L"Fills; shows the start"), Tr(L"Llena; se ve el final", L"Fills; shows the end"), Tr(L"Entera, con franjas negras", L"Whole, with black bars"), Tr(L"Llena; recorta lo que sobra", L"Fills; crops the excess"), Tr(L"Estirada hasta llenar", L"Stretched to fill")};
        Segments(cr - sw, row(Tr(L"Encuadre", L"Framing"), tip[o.fit]), sw, 38, {L"Auto", Tr(L"Inicio", L"Start"), Tr(L"Final", L"End"), Tr(L"Entero", L"Whole"), Tr(L"Llenar", L"Fill")}, o.fit, [](int k) { SetOpt(L"encuadre_", k); }); }
    size_t rest = P.hits.size(); float dim = y; int own = CfgInt((L"fps_" + m.key).c_str(), 0);
    Segments(cr - sw, row(Tr(L"Fluidez", L"Smoothness"), Tr(L"Imágenes por segundo", L"Frames per second")), sw, 38, {L"Auto", L"24", L"30", L"60"}, own == 0 ? 0 : own == 24 ? 1 : own == 30 ? 2 : 3, [](int k) { int v[] = {0, 24, 30, 60}; SetOpt(L"fps_", v[k]); });
    int sp = o.speed; Segments(cr - sw, row(Tr(L"Velocidad", L"Speed"), Tr(L"Más lento o más rápido", L"Slower or faster")), sw, 38, {Tr(L"0,5×", L"0.5×"), Tr(L"0,75×", L"0.75×"), L"1×", Tr(L"1,5×", L"1.5×"), L"2×"}, sp == 50 ? 0 : sp == 75 ? 1 : sp == 100 ? 2 : sp == 150 ? 3 : sp == 200 ? 4 : -1, [](int k) { int v[] = {50, 75, 0, 150, 200}; SetOpt(L"ritmo_", v[k], Many() && Layout() == LAY_SPAN); });
    if (many) {
        at = row(Tr(L"Desfase", L"Delay"), Tr(L"Cuánto va por detrás del resto", L"How far behind the others")); bool par = Synced() || lay == LAY_SPAN || o.delay <= 0; wchar_t v[24]; swprintf_s(v, L"+%.1f s", o.delay); if (Spanish()) for (auto& c : v) if (c == L'.') c = L',';
        if (lay == LAY_SPAN) Text(Tr(L"Siempre a la par", L"Always together"), P.body, {cr - sw, at + 9, cr, at + 32}, C(kDim), RIGHT);
        else { Text(par ? Tr(L"A la par", L"Together") : v, P.mid, {cr - sw + 50, at + 9, cr - 50, at + 32}, C(kText), CENTER);
            for (int k = 0; k < 2; k++) { D2D1_RECT_F b{k ? cr - 44 : cr - sw, at, k ? cr : cr - sw + 44, at + 38}; int i = AddHit(b, [k] { Shift(k ? 5 : -5); }); float hot = To(L"paso" + std::to_wstring(k), P.hot == i ? 1.f : 0.f); Fill(b, 9, C(0xFFFFFF, .075f + .06f * hot)); Text(k ? L"\xE710" : L"\xE738", P.iconS, {b.left, b.top + 12, b.right, b.bottom}, C(kText), CENTER); FocusRing(i, b, 9); } }
    }
    if (o.still || !moves) { P.hits.resize(rest); Fill({x - 4, dim + 2, cr + 4, y - 4}, 8, C(kInk, .72f)); }      // una imagen fija no tiene nada de esto
    Line(x, y, cr); y += 12; float bw = many ? (cr - x - 12) / 2 : cr - x;
    if (many) Button(L"\xE8C8", Tr(L"Copiar a todas", L"Copy to all"), {x, y, x + bw, y + 40}, false, [] { auto from = P.mons[P.target].key; for (auto k : {L"fps_", L"ritmo_", L"encuadre_", L"quieta_"}) SetOpt(k, CfgInt((k + from).c_str(), 0), true); Say(Tr(L"Todas las pantallas tienen ya estos ajustes.", L"Every screen now has these settings.")); });
    Button(L"\xE7A7", Tr(L"Restablecer", L"Reset"), {cr - bw, y, cr, y + 40}, false, [] { for (auto k : {L"fps_", L"ritmo_", L"encuadre_", L"quieta_", L"desfase_"}) SetOpt(k, 0, !wcscmp(k, L"ritmo_") && Many() && Layout() == LAY_SPAN); });
    for (size_t i = first; i < P.hits.size(); i++) P.hits[i].scrolls = true;
    P.rt->PopAxisAlignedClip();
}

// ---------- Páginas ----------
#include "accesible.h"
#include "mandos.h"
#include "personal.h"
static void Redye(); static void Edge_(); static void Chance(); static void Restyle(std::initializer_list<std::pair<const wchar_t*, int>> set, bool again = false);
#include "copia.h"
static void Forgotten(const std::wstring& id) { Tc.erase(id); if (Z.id == id) { KillTimer(P.wnd, 7); Z.dirty = false; Z.id.clear(); Z.shown.reset(); Z.undo.clear(); Z.redo.clear(); } }
static bool Copied() { return Z.have; }
static void PasteMany(const std::vector<std::wstring>& ids) {      // los ajustes copiados en «Personalizar», en todos los marcados
    Keep_(); bool used = false; for (auto& id : ids) { if (id == L"original") continue; Forgotten(id); SaveTouch(id, Z.copied); SetLook(id, Z.tint); DropFitted(id.substr(id.find(L':') + 1)); used |= InUse(id); } P.chosen.clear(); if (used) Tell(WMA_RELOAD); Refresh(); Say(Tr(L"Ajustes pegados. Los originales no se tocan.", L"Settings pasted. The originals are not touched."));
}
// Si se mueve. Como IsAnimated, pero con los retoques que ya se han leído: aquí se pregunta en cada repintado.
static bool Moves(const std::wstring& id) { if (!IsPicture(id)) return IsAnimated(id); if (!CfgIn(L"vida", id).empty()) return true; if (!Tc.count(id)) TouchOf(id); auto c = TouchOf(id); if (!c || c->layers.empty()) return false; if (c->layers.size() > 1 || !c->layers[0].keys.empty() || !c->layers[0].code.empty()) return true; for (auto& f : c->layers[0].fx) if (f.on && kFx[f.id].live) return true; return false; }
static void Fresh(const std::wstring& id) { Customise(id); Say(Tr(L"Ya es tu fondo. Aquí puedes cambiarlo; si te gusta así, cierra y listo.", L"It is your wallpaper now. Change it here; if you like it as is, just close.")); if (!CfgKeys(L"pendiente").empty()) if (HANDLE h = Launch(L"--optimizar")) CloseHandle(h); }      // llega con el clic derecho: ya puesto, y a la vista los mandos para retocarlo
static void Header(float x, const wchar_t* title, const wchar_t* sub, float right) { Text(title, P.title, {x, kTop + 6, right, kTop + 42}, C(kText)); Text(sub, P.body, {x, kTop + 40, right, kTop + 62}, C(kDim)); }

static void Progress(float r) {
    float bx = r - 330; D2D1_RECT_F bar{bx, kTop + 40, r - 104, kTop + 45}; Text(Doing(), P.small_, {bx, kTop + 17, r - 104, kTop + 35}, C(kDim)); Fill(bar, 2.5f, C(0xFFFFFF, .12f));
    if (P.progress > 0) FillAcc({bar.left, bar.top, bar.left + (bar.right - bar.left) * P.progress / 100.f, bar.bottom}, 2.5f);
    else { float w = (bar.right - bar.left - 50) * (.5f - .5f * std::cos((GetTickCount64() - P.since) / 700.f)); FillAcc({bar.left + w, bar.top, bar.left + w + 50, bar.bottom}, 2.5f); SetTimer(P.wnd, 5, 110, nullptr); }      // sin cuenta posible: se ve que sigue vivo
    Button(L"\xE711", Tr(L"Parar", L"Stop"), {r - 92, kTop + 12, r, kTop + 50}, false, StopAll);
}
// Lo que gasta el fondo ahora mismo, medido de verdad.
static struct { double cpu = -1; size_t ram = 0; ULONGLONG was = 0, at = 0, born = 0; DWORD pid = 0; } Us;
static void Measure() {
    if (GetTickCount64() - Us.at < 2400 && Us.at) return; HWND h = Host(); DWORD host = 0; if (!h) { Us.cpu = -1; return; } GetWindowThreadProcessId(h, &host); DWORD pid = 0; if (HANDLE p = Us.pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, Us.pid) : nullptr) { if (WaitForSingleObject(p, 0) == WAIT_TIMEOUT) pid = Us.pid; CloseHandle(p); } HANDLE q = pid ? INVALID_HANDLE_VALUE : CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e{sizeof e}; if (q != INVALID_HANDLE_VALUE) { auto me = ExePath(); auto n = me.substr(me.find_last_of(L'\\') + 1); for (BOOL ok = Process32FirstW(q, &e); ok; ok = Process32NextW(q, &e)) if (e.th32ParentProcessID == host && !_wcsicmp(e.szExeFile, n.c_str())) pid = e.th32ProcessID; CloseHandle(q); }
    ULONGLONG now = GetTickCount64(), c = 0; if (!pid) { Us = {0, 0, 0, now, 0}; return; } if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { FILETIME a, b, k, u; if (GetProcessTimes(p, &a, &b, &k, &u)) c = (ULONGLONG(k.dwHighDateTime) << 32 | k.dwLowDateTime) + (ULONGLONG(u.dwHighDateTime) << 32 | u.dwLowDateTime); struct { PROCESS_MEMORY_COUNTERS_EX m; SIZE_T priv; ULONG64 shared; } m{{sizeof m}}; if (GetProcessMemoryInfo(p, (PROCESS_MEMORY_COUNTERS*)&m, sizeof m)) Us.ram = m.priv; else { PROCESS_MEMORY_COUNTERS o{sizeof o}; if (GetProcessMemoryInfo(p, &o, sizeof o)) Us.ram = o.WorkingSetSize; } if (pid != Us.pid) Us.born = now; CloseHandle(p); }      // solo la suya, como el Administrador de tareas: lo compartido con Windows no cuenta
    SYSTEM_INFO si; GetSystemInfo(&si); if (pid == Us.pid && now > Us.at && c >= Us.was) Us.cpu = (c - Us.was) / 1e4 / double(now - Us.at) / si.dwNumberOfProcessors * 100; else Us.cpu = -1; Us.was = c; Us.at = now; Us.pid = pid;
}
static const wchar_t* Kind_(const std::wstring& id) { return IsCreation(id) ? Tr(L"Creación", L"Creation") : id.rfind(L"video:", 0) == 0 ? Tr(L"Vídeo", L"Video") : id == L"original" ? Tr(L"De Windows", L"From Windows") : IsPicture(id) ? Tr(L"Imagen", L"Picture") : Tr(L"Escena en directo", L"Live scene"); }
// Los dos primeros bloques mezclan una pieza grande con varias pequeñas; después sigue ordenada, para encontrar rápido entre muchos.
struct Tiles {
    float left, cw, ch, gap; int cols, per, blocks;
    D2D1_RECT_F At(int k) const {
        auto box = [&](int c, int r, int n) { float x = left + c * (cw + gap), y = r * (ch + gap); return D2D1_RECT_F{x, y, x + cw * n + gap * (n - 1), y + ch * n + gap * (n - 1)}; };
        if (k < per * blocks) { int b = k / per, j = k % per, w = cols - 2; return j ? box((j - 1) % w + (b ? 0 : 2), b * 2 + (j - 1) / w, 1) : box(b ? w : 0, b * 2, 2); } int q = k - per * blocks; return box(q % cols, q / cols + blocks * 2, 1);
    }
    float Tall(int n) const { float h = 0; for (int k = std::max(0, n - per - cols); k < n; k++) h = std::max(h, At(k).bottom); return h; }
};
static Tiles Lay_(float left, float right, int n) {
    int mode = std::clamp(CfgInt(L"rejilla", 0), 0, 2); float least = mode == 2 ? 172.f : mode == 1 ? 320.f : 240.f, gap = mode == 2 ? 12.f : 16.f; int cols = std::max(2, int((right - left + gap) / (least + gap))), per = 1 + (cols - 2) * 2; float cw = (right - left - gap * (cols - 1)) / cols;
    return {left, cw, cw * 9 / 16, gap, cols, per, mode == 0 && cols >= 4 ? std::min(2, n / per) : 0};
}
static void Cards(float left, float right, float base, float clip, float bottom) {
    std::vector<int> V; auto& find = P.field[L"#buscar"]; std::wstring lot; if (P.show >= 6) { auto all = CfgKeys(L"listas"); if (P.show - 6 < (int)all.size()) lot = L"|" + CfgIn(L"listas", all[P.show - 6]); } for (int k = 0; k < (int)P.items.size(); k++) { auto& i = P.items[k]; bool vid = i.id.rfind(L"video:", 0) == 0, pic = IsPicture(i.id), art = IsCreation(i.id); if (Match(i.title, find) && (P.show == 0 || (P.show == 1 && i.fav) || (P.show == 2 && vid) || (P.show == 5 && art) || (P.show == 3 && !vid && !pic && !art && i.id != L"original") || (P.show == 4 && (pic || i.id == L"original")) || (!lot.empty() && lot.find(L"|" + i.id + L"|") != lot.npos))) V.push_back(k); }
    P.listed.clear(); for (int k : V) P.listed.push_back(P.items[k].id); if (!P.chosen.empty()) { std::unordered_map<std::wstring, int> here; for (auto& id : P.listed) here[id] = 1; P.chosen.erase(std::remove_if(P.chosen.begin(), P.chosen.end(), [&](auto& id) { return !here.count(id); }), P.chosen.end()); }      // lo que no se ve no sigue marcado
    int n = (int)V.size() + 1; auto T = Lay_(left, right, n); float y0 = base, rise = (1 - To(L"pagina", 1.f)) * 26; P.maxScroll = std::max(0.f, base + To(L"desplaza", P.scroll) + T.Tall(n) + 40 - bottom); if (!P.reveal.empty()) { for (int k = 0; k < n - 1; k++) if (P.items[V[k]].id == P.reveal) P.scroll = std::clamp(base + To(L"desplaza", P.scroll) + T.At(k).top - clip - 60, 0.f, P.maxScroll); P.reveal.clear(); }
    P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); P.clipTop = clip; P.clipBottom = bottom; P.rt->PushAxisAlignedClip({left - 24, clip, right + 24, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); std::wstring over;
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < n; k++) {      // la que está bajo el ratón se pinta la última: crece por encima de sus vecinas
        auto a = T.At(k); float x = a.left, cw = a.right - a.left, ch = a.bottom - a.top, y = y0 + a.top + rise * (1 + a.top / 400); D2D1_RECT_F c{x, y, x + cw, y + ch}; bool last = k == n - 1, seen = y < bottom + 40 && y + ch > clip - 40; auto id = last ? std::wstring() : P.items[V[k]].id; bool top = seen && !last && To(L"t" + id, P.over == id ? 1.f : 0.f) > .02f; if (top != (pass == 1)) continue;
        if (last) { int i = AddHit(c, Browse, true); if (y > bottom || y + ch < clip) continue; float hot = To(L"arrastra", P.hot == i ? 1.f : 0.f); Fill(c, 12, C(0xFFFFFF, .025f + .04f * hot)); Stroke({c.left + 1, c.top + 1, c.right - 1, c.bottom - 1}, 12, Mix(0x6A7086, kGlow, hot), 1.4f, P.dash); Text(L"\xE710", P.iconL, {x, y + ch / 2 - 34, x + cw, y + ch / 2}, C(kLabel), CENTER); Text(Tr(L"Arrastra aquí un vídeo, imagen o carpeta", L"Drop a video, picture or folder here"), P.small_, {x + 12, y + ch / 2 + 8, x + cw - 12, y + ch / 2 + 40}, C(kDim), CENTER); FocusRing(i, c, 12); continue; }
        auto& it = P.items[V[k]]; int i = AddHit(c, [id] { if (!Choosing(id)) Use(id); }, true, [id] { OpenMenu(id); }); if (!seen) { if ((y > bottom + 900 || y + ch < clip - 900) && it.thumb) { it.thumb.reset(); it.tried = false; } continue; } if (P.hot == i) over = id; float hot = P.anim[L"t" + id], g = 7 * hot; bool big = cw > T.cw * 1.5f; if (big) Enlarge(it); Thumb(it); bool sel = Each() ? P.on[P.target] == id : P.current == id, own = id != L"original"; float on = To(L"s" + id, sel ? 1.f : 0.f), down = To(L"baja" + id, P.hot == i && P.press ? 1.f : 0.f); g -= 4 * down; D2D1_RECT_F b{c.left - g, c.top - g * .56f, c.right + g, c.bottom + g * .56f};
        if (hot > .02f) for (int q = 6; q > 0; q--) Stroke({b.left - q * 1.5f, b.top - q * 1.5f + 5, b.right + q * 1.5f, b.bottom + q * 1.5f + 5}, 12 + q * 1.5f, Raw(0, .075f * hot), 3); if (on > .01f) for (int q = 5; q > 0; q--) Stroke({b.left - q * 1.6f, b.top - q * 1.6f, b.right + q * 1.6f, b.bottom + q * 1.6f}, 12 + q * 1.6f, C(kAcc, .10f * on), 3);
        Fill(b, 12, C(Blend(kInk, 0xFFFFFF, .06f))); if (it.thumb) Pic(it.thumb, b, b, 12, To(L"mini" + id, 1.f), 1 + .03f * hot); else if (it.tried) { Ramp(b, {b.left, b.top}, {b.right, b.bottom}, C(kPicked), C(kInk), 12); Text(L"\xE91B", P.iconL, {b.left, (b.top + b.bottom) / 2 - 16, b.right, b.bottom}, C(kLabel), CENTER); }
        if (P.over == id && P.motion && own && Moves(id) && GetTickCount64() - P.overAt > 260 && P.menu.empty()) { auto& q = Play(L"tarjeta"); q.drawn = true; q.box = b; StageId(q.s, id, TouchOf(id)); StageSize(q.s, UINT(std::min(560.f, (cw + 14) * P.dpi)), UINT(std::min(315.f, (ch + 8) * P.dpi))); StageMouse(q.s, (P.at.x - b.left) / (b.right - b.left), (P.at.y - b.top) / (b.bottom - b.top), true); StageView v; auto live = See(q, &v); float in = To(L"vivo" + id, live && v.fresh ? 1.f : 0.f); if (live && v.fresh) Live(q, live, b, b, 12, in); }      // cobra vida bajo el ratón
        D2D1_RECT_F foot{b.left, b.bottom - 74, b.right, b.bottom}; P.rt->PushAxisAlignedClip(foot, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); Ramp(b, {0, b.bottom - 74}, {0, b.bottom}, C(0x05060A, 0), C(0x05060A, .86f), 12); P.rt->PopAxisAlignedClip();
        if (P.edit == id) { D2D1_RECT_F e{b.left + 10, b.bottom - 38, b.right - 10, b.bottom - 8}; Fill(e, 7, C(kInk)); Stroke(e, 7, C(kAcc), 1.5f); TextLine(e, 8); AddHit(e, [] { P.inBox = true; P.all = false; P.caret = P.text.size(); }, true); }
        else { bool tune = id == P.tuning && P.tuned >= 0; Text(it.title, big ? P.head : P.mid, {b.left + 13, b.bottom - (big ? 46 : 43), b.right - 13 - 96 * hot, b.bottom - 20}, C(0xFFFFFF)); std::wstring sub2 = tune ? Tr(L"Optimizando ", L"Optimising ") + std::to_wstring(P.tuned) + L" %" : Kind_(id); if (own && !Tc.count(id)) TouchOf(id); if (TouchOf(id)) sub2 += Tr(L", personalizado", L", customised"); Text(sub2, P.small_, {b.left + 13, b.bottom - 24, b.right - 13 - 96 * hot, b.bottom - 6}, C(0xFFFFFF, .68f)); }
        if (sel || on > .01f) { std::wstring w; if (Each()) for (size_t m = 0; m < P.on.size(); m++) if (P.on[m] == id) w += (w.empty() ? L"" : L", ") + std::to_wstring(m + 1); float tw = w.empty() ? 0 : Width(w, P.small_) + 6; D2D1_RECT_F q{b.left + 10, b.top + 10, b.left + 42 + tw, b.top + 32}; FillAcc(q, 11, on); D2D1_RECT_F eq{q.left + 9, q.top + 3, q.left + 24, q.top + 18}; if (eq.top > clip && eq.bottom < bottom) Pulse(eq, [q, on] { double t = GetTickCount64() / 1000.; bool go = P.state == HS_PLAYING || P.state == HS_PAUSED; for (int e = 0; e < 3; e++) { float h = 4 + (go && P.motion ? 7 * std::abs(std::sin(float(t * (2.1 + e * .7) + e))) : 3); Fill({q.left + 10 + e * 4.6f, q.top + 16 - h, q.left + 13 + e * 4.6f, q.top + 16}, 1, C(kOn, on)); } }); if (tw > 0) Text(w, P.small_, {q.left + 27, q.top + 3, q.right, q.bottom}, C(kOn, on)); Stroke({b.left + 1, b.top + 1, b.right - 1, b.bottom - 1}, 11.5f, C(kGlow, on), 2); }
        auto dot = [&](int k2, const wchar_t* icon, std::function<void()> act, float show, UINT col) { if (show < .02f) return; float cx = b.right - 22 - k2 * 31.f; D2D1_RECT_F q{cx - 14, b.bottom - 40, cx + 14, b.bottom - 12}; int n2 = AddHit(q, std::move(act), true); if (P.hot == n2) over = id; Fill(q, 14, C(P.hot == n2 ? 0xFFFFFF : 0x000000, (P.hot == n2 ? .26f : .42f) * show)); Text(icon, P.iconS, {q.left, q.top + 7, q.right, q.bottom}, C(col, show), CENTER); }; if (P.edit != id && P.chosen.empty()) { dot(0, L"\xE712", [id] { P.mouse = P.at; OpenMenu(id); }, hot, 0xFFFFFF); if (own) dot(1, L"\xE771", [id] { Customise(id); }, hot, 0xFFFFFF); dot(own ? 2 : 1, it.fav ? L"\xE735" : L"\xE734", [id] { Favorite(id); }, hot, it.fav ? 0xFFD166 : 0xFFFFFF); }
        if (float pick = To(L"elige" + id, Chosen(id) ? 1.f : 0.f), see = std::max({pick, hot, P.chosen.empty() ? 0.f : .8f}); own && see > .02f && P.edit != id) {      // el círculo para marcar varios
            float cx = b.left + 24, cy = b.top + (sel ? 52 : 24); D2D1_RECT_F q{cx - 14, cy - 14, cx + 14, cy + 14}; int n3 = AddHit(q, [id] { Choose(id); }, true); if (P.hot == n3) over = id; if (pick > .01f) Stroke({b.left + 1.5f, b.top + 1.5f, b.right - 1.5f, b.bottom - 1.5f}, 11, C(kGlow, pick), 3); P.br->SetColor(C(0, .45f * see)); P.rt->FillEllipse({{cx, cy}, 11, 11}, P.br); P.br->SetColor(C(kAcc, pick)); P.rt->FillEllipse({{cx, cy}, 11, 11}, P.br); P.br->SetColor(C(0xFFFFFF, (P.hot == n3 ? 1.f : .8f) * see)); P.rt->DrawEllipse({{cx, cy}, 10.5f, 10.5f}, P.br, 1.5f); Text(L"\xE73E", P.iconS, {cx - 10, cy - 7, cx + 10, cy + 9}, C(kOn, pick), CENTER); }
        if (it.fav && hot < .9f) { P.br->SetColor(C(0, .5f * (1 - hot))); P.rt->FillEllipse({{b.right - 21, b.top + 20}, 13, 13}, P.br); } if (it.fav && hot < .9f) Text(L"\xE735", P.iconS, {b.right - 31, b.top + 13, b.right - 11, b.top + 31}, C(0xFFD166, 1 - hot), CENTER); FocusRing(i, b, 12);
    }
    P.rt->PopAxisAlignedClip(); if (over != P.over) { P.over = over; P.overAt = GetTickCount64(); if (!over.empty()) SetTimer(P.wnd, 8, 280, nullptr); Repaint(); }
    if (P.maxScroll > 0) { float hgt = bottom - clip, all = hgt + P.maxScroll, bar = std::max(40.f, hgt * hgt / all), y = clip + (hgt - bar) * To(L"desplaza", P.scroll) / P.maxScroll; Fill({P.w - 9, y, P.w - 6, y + bar}, 1.5f, C(0xFFFFFF, .24f)); }
}
static void Drawer() {      // ajustes rápidos: salen de un lado y se van al pulsar fuera
    float k = To(L"cajon", P.drawer ? 1.f : 0.f); if (k < .005f) return; Fill({0, 0, P.w, P.h}, 0, Raw(0, .5f * k)); if (P.drawer) P.hits.clear(); if (P.drawer) AddHit({0, 0, P.w, P.h}, [] { P.drawer = false; }); float x0 = P.w - (kSide + 12) * k; D2D1_RECT_F s{x0, 12, x0 + kSide, P.h - 12}; Fill(s, 16, C(Blend(kInk, 0xFFFFFF, .075f))); if (P.drawer) AddHit(s, [] {});
    float x = s.left + 24, w = kSide - 48, y = s.top + 22; Text(Tr(L"Ajustes rápidos", L"Quick settings"), P.title, {x, y, x + w, y + 36}, C(kText)); y += 48; Text(Tr(L"Fluidez", L"Smoothness"), P.body, {x, y, x + w, y + 22}, C(kLabel)); y += 28; Speeds(x, y, w); y += 52; static const int dots[] = {0, 8, 9, 10, 15, 16, 22}; for (int n = 0; n < 8; n++) { float cx = x + 14 + n * (w - 28) / 7, cy = y + 12; D2D1_RECT_F b{cx - 17, cy - 17, cx + 17, cy + 17}; int i = P.drawer ? AddHit(b, [n] { if (n < 7) Restyle({{L"tema", dots[n]}}); else Chance(); }) : -1; float r = 11 + 2 * To(L"punto" + std::to_wstring(n), P.hot >= 0 && P.hot == i ? 1.f : 0.f); if (n == 7) { Fill(b, 17, C(0xFFFFFF, .07f)); Text(L"\xE8B1", P.iconS, {b.left, cy - 8, b.right, b.bottom}, C(kLabel), CENTER); Hear(b, Tr(L"Colores al azar", L"Random colours"), CENTER); continue; } auto& q = kHues[dots[n]]; Ramp({cx - r, cy - r, cx + r, cy + r}, {cx - r, cy - r}, {cx + r, cy + r}, Raw(n ? q.a : Lit.toA), Raw(n ? q.b : Lit.toB), r); Hear(b, Tr(q.es, q.en), CENTER); if (CfgInt(L"tema", 0) == dots[n]) Stroke({cx - 15, cy - 15, cx + 15, cy + 15}, 15, C(0xFFFFFF), 1.8f); if (i >= 0) FocusRing(i, b, 17); } y += 40; float row = std::clamp((s.bottom - y - 110) / 11, 27.f, 40.f); for (int n = 0; n < 4; n++, y += row) Row(kSettings[n], x, y, w, row); y += 12; Text(Tr(L"Escritorio de Windows", L"Windows desktop"), P.body, {x, y, x + w, y + 22}, C(kLabel)); y += 28; for (int n = 4; n < 10; n++, y += row) Row(kSettings[n], x, y, w, row);
}
static void FlipSound() {      // desde la portada; si aun así no se oye, se dice por qué
    AskSound(); if (P.heard == 1 || P.heard == 6 || P.heard == 7) { Say(P.heard == 6 ? Tr(L"Está silenciado en el mezclador de volumen de Windows: clic derecho en el altavoz, junto al reloj.", L"It is muted in the Windows volume mixer: right-click the speaker next to the clock.") : P.heard == 1 ? Tr(L"Este fondo no lleva sonido. Con los que sí, se oirá.", L"This wallpaper has no sound. Those that do will be heard.") : SoundSaid(7)); return; }
    kSettings[18].flip(); if (!SoundOn()) Say(Tr(L"Sonido del fondo apagado.", L"Wallpaper sound is off.")); else SetTimer(P.wnd, 10, 900, nullptr);
}
static void StartGuide(int k); static void OpenBring(); static void Notice(D2D1_RECT_F b, float a);
static bool Copied(); static void PasteMany(const std::vector<std::wstring>& ids);
static void ChosenBar() {      // qué hacer con todos los marcados
    float k = To(L"marcados", P.chosen.empty() ? 0.f : 1.f); if (k < .01f) return; static size_t n = 0; if (!P.chosen.empty()) n = P.chosen.size(); auto said = std::to_wstring(n) + (n == 1 ? Tr(L" elegido", L" selected") : Tr(L" elegidos", L" selected"));
    bool fav = std::all_of(P.chosen.begin(), P.chosen.end(), [](auto& id) { return !CfgIn(L"favoritos", id).empty(); }); struct Act { const wchar_t *icon, *name; std::function<void()> f; }; std::vector<Act> act = {{fav ? L"\xE735" : L"\xE734", fav ? Tr(L"Quitar favoritos", L"Unfavourite") : Tr(L"Favoritos", L"Favourites"), [fav] { for (auto& id : P.chosen) CfgPut(L"favoritos", id, fav ? nullptr : L"1"); P.chosen.clear(); Refresh(); }},
        {L"\xE8FD", Tr(L"Listas", L"Lists"), [] { P.menuAt = P.mouse; ListsFor(P.chosen); P.menuAt.y -= 60 + 34.f * P.menu.size(); }}, {L"\xE74D", Tr(L"A la papelera", L"Recycle bin"), [] { Remove(P.chosen); }}, {L"\xE8B3", Tr(L"Todos", L"All"), ChooseAll}, {L"\xE711", Tr(L"Cancelar", L"Cancel"), [] { P.chosen.clear(); }}}; if (Copied()) act.insert(act.begin() + 2, Act{L"\xE77F", Tr(L"Pegar ajustes", L"Paste settings"), [] { PasteMany(P.chosen); }});
    float w = Width(said, P.mid) + 44; for (auto& a : act) w += Width(a.name, P.mid) + 60; float x = (P.w - w) / 2, y = P.h - 82 * k; D2D1_RECT_F b{x, y, x + w, y + 58}; for (int g = 7; g > 0; g--) Stroke({b.left - g, b.top - g + 4, b.right + g, b.bottom + g + 4}, 16.f + g, Raw(0, .07f * k), 2); Fill(b, 16, C(Blend(kInk, 0xFFFFFF, .11f), k)); AddHit(b, [] {});
    Text(said, P.mid, {x + 22, y + 19, b.right, y + 44}, C(kText, k)); x += Width(said, P.mid) + 38; if (!P.chosen.empty()) for (auto& a : act) { float bw = Width(a.name, P.mid) + 52; Button(a.icon, a.name, {x, y + 10, x + bw, y + 48}, false, a.f); x += bw + 8; }
}
// Para quien abre el programa por primera vez: tres puertas, de un clic cada una. Se va al usar una, al cerrarla o en cuanto hay fondos propios.
static bool Novice() { return !CfgInt(L"primeros", 0) && !P.items.empty() && std::none_of(P.items.begin(), P.items.end(), [](auto& i) { return i.id != L"original" && i.id.rfind(L"escena:", 0) != 0; }); }
static void FirstSteps(D2D1_RECT_F b, float a) {
    Text(Tr(L"¿Por dónde empiezo?", L"Where do I start?"), P.head, {b.left, b.top, b.right - 50, b.top + 26}, C(kText, a)); Mini(L"\xE711", L"cierraprimeros", {b.right - 30, b.top - 4, b.right, b.top + 26}, true, [] { CfgSet(L"primeros", L"1"); }); { auto t = Tr(L"Enséñame paso a paso", L"Show me step by step"); float w = Width(t, P.mid) + 54; Button(L"\xE7BE", t, {b.right - 42 - w, b.top - 6, b.right - 42, b.top + 28}, true, [] { StartGuide(0); }, true); }
    static const struct { const wchar_t *icon, *name, *help; void (*go)(); } way[] = {{L"\xE8F1", Tr(L"Elegir uno ya hecho", L"Pick a ready-made one"), Tr(L"Un clic y es tu fondo. Sin descargar nada.", L"One click and it's yours. Nothing to download."), [] { P.page = PAGE_GALLERY; P.scroll = 0; P.anim[L"desplaza"] = 0; P.anim[L"pagina"] = 0; }},
        {L"\xE8B9", Tr(L"Poner un vídeo o una foto", L"Use a video or a photo"), Tr(L"De tu PC. También puedes arrastrarlo aquí.", L"From your PC. You can also drop it here."), Browse}, {L"\xE771", Tr(L"Cambiar el que ves", L"Change the one you see"), Tr(L"Colores, efectos, un reloj… y siempre se puede deshacer.", L"Colours, effects, a clock… and you can always undo."), [] { Customise(P.on.empty() ? P.current : P.on[P.target]); }}};
    float gap = 14, w = (b.right - b.left - gap * 2) / 3; for (int k = 0; k < 3; k++) { D2D1_RECT_F c{b.left + (w + gap) * k, b.top + 38, b.left + (w + gap) * k + w, b.bottom}; int i = AddHit(c, way[k].go); float hot = To(L"puerta" + std::to_wstring(k), P.hot == i ? 1.f : 0.f); Fill(c, 14, C(0xFFFFFF, (.06f + .05f * hot) * a)); Stroke({c.left + .5f, c.top + .5f, c.right - .5f, c.bottom - .5f}, 14, C(kGlow, (.18f + .6f * hot) * a), 1); FillAcc({c.left + 18, c.top + 20, c.left + 58, c.top + 60}, 12, a); Text(way[k].icon, P.icon, {c.left + 18, c.top + 29, c.left + 58, c.top + 60}, C(kOn, a), CENTER); Text(way[k].name, P.mid, {c.left + 72, c.top + 18, c.right - 12, c.top + 42}, C(kText, a)); Text(way[k].help, P.wrap, {c.left + 72, c.top + 43, c.right - 12, c.bottom - 6}, C(kDim, a)); FocusRing(i, c, 14); }
}
static void Home(float slide) {
    float l = kNav + kPad, r = P.w - kPad, sc = To(L"desplaza", P.scroll), hero = std::clamp(P.h * (Novice() ? .58f : .68f), 360.f, 780.f), y1 = hero - sc; HeroEnd = y1; auto id = P.on.empty() ? P.current : P.on[P.target]; Measure();
    if (y1 > 0) { Dusk dusk;      // la portada: tu fondo, en vivo y a sangre
        D2D1_RECT_F h{kNav, 0, P.w, y1}, all{kNav, -sc * .45f, P.w, hero - sc * .45f}; P.rt->PushAxisAlignedClip(h, D2D1_ANTIALIAS_MODE_ALIASED); auto& q = Play(L"portada"); q.box = h; q.drawn = true; float vw = all.right - all.left, vh = hero, z = std::min(1.f, 1600 / (vw * P.dpi)); StageId(q.s, id, TouchOf(id)); StageSize(q.s, UINT(vw * P.dpi * z), UINT(vh * P.dpi * z)); StageFit(q.s, FIT_FILL); StageTime(q.s, -1, P.state != HS_MANUAL, P.mons.empty() ? 1 : OptionsOf(P.mons[P.target]).speed / 100.); { float mx = (P.at.x - all.left) / vw, my = (P.at.y - all.top) / vh; StageMouse(q.s, mx, my, my < 1 && my > 0 && mx > 0); }
        StageView v; auto film = See(q, &v); for (auto& it : P.items) if (it.id == id) Enlarge(it); auto t = ThumbOf(id); bool ready = film && v.mine; float in = To(L"entra", ready ? 1.f : 0.f); if (t && in < 1) Pic(t, all, all, 0, 1, 1, true); if (ready) Live(q, film, all, h, 0, in); if (Lit.from != P.last) { P.last = Lit.from; P.anim[L"entra"] = 0; }
        Ramp(h, {0, y1 - hero * .56f}, {0, y1}, C(kInk, 0), C(kInk, 1)); Ramp({kNav, 0, P.w, 90}, {0, 0}, {0, 90}, C(kInk, .78f), C(kInk, 0)); Ramp({kNav, 0, kNav + vw * .5f, y1}, {kNav, 0}, {kNav + vw * .5f, 0}, C(kInk, .62f), C(kInk, 0)); if (dusk.was) Ramp({kNav, y1 - 34, P.w, y1}, {0, y1 - 34}, {0, y1}, Raw(Flip(kInk), 0), Raw(Flip(kInk))); P.rt->PopAxisAlignedClip();
        float a = std::clamp(1 - sc / (hero * .55f), 0.f, 1.f), y = y1 - 192 + slide; if (a > .02f) {
            UINT dot = P.state == HS_PLAYING ? kGreen : P.state == HS_ERROR ? kRed : 0xC3C8D6; if (y > 12) Pulse({l - 5, y, l + 17, y + 22}, [=] { P.br->SetColor(C(dot, .25f * a)); float pulse = P.state == HS_PLAYING && P.motion ? 2.5f * std::abs(std::sin(GetTickCount64() / 900.f)) : 0; P.rt->FillEllipse({{l + 6, y + 11}, 7 + pulse, 7 + pulse}, P.br); P.br->SetColor(C(dot, a)); P.rt->FillEllipse({{l + 6, y + 11}, 4.5f, 4.5f}, P.br); });
            std::wstring st = StateText(P.state); if (P.state < 0 && GetTickCount64() - P.born < 5000) st = Tr(L"Abriendo…", L"Starting…"); else if (P.state == HS_PAUSED) st += Tr(L", sin gastar nada mientras no se ve", L", using nothing while out of sight"); else if (Us.pid && Us.cpu >= 0 && Us.at - Us.born > 6000) st += Tr(L", usando un ", L", using ") + Num(float(Us.cpu), L"%.1f") + Tr(L" % de procesador y ", L"% CPU and ") + std::to_wstring(std::max<size_t>(1, Us.ram >> 20)) + L" MB"; else if (P.state >= 0 && !Us.pid && P.state != HS_PLAYING) st += Tr(L", sin gastar nada", L", using nothing"); Text(st, P.body, {l + 22, y, r, y + 24}, C(0xFFFFFF, .82f * a)); Text(TitleOf(id), P.huge, {l - 3, y + 24, r, y + 102}, C(0xFFFFFF, a));
            float x = l; y += 110; auto wide = [&](const wchar_t* icon, const wchar_t* t2, bool acc, std::function<void()> f) { float w = Width(t2, P.mid) + 62; if (!acc) Fill({x, y, x + w, y + 44}, 9, C(kInk, .5f)); Button(icon, t2, {x, y, x + w, y + 44}, acc, std::move(f)); x += w + 10; }; if (id != L"original") wide(L"\xE771", Tr(L"Personalizar", L"Customise"), true, [id] { Customise(id); }); bool paused = P.state == HS_MANUAL; wide(paused ? L"\xE768" : L"\xE769", paused ? Tr(L"Reanudar", L"Resume") : Tr(L"Pausar", L"Pause"), false, kSettings[2].flip); if (!CfgGet(L"atras", L"").empty()) wide(L"\xE892", Tr(L"Anterior", L"Previous"), false, [] { if (HANDLE h = Launch(L"--anterior")) CloseHandle(h); }); wide(L"\xE893", Tr(L"Siguiente", L"Next"), false, [] { if (HANDLE h = Launch(L"--siguiente")) CloseHandle(h); }); int say_ = SoundOn() ? P.heard : 0; static const wchar_t* const tells[] = {Tr(L"Activar sonido", L"Sound on"), Tr(L"Sin sonido", L"No sound"), Tr(L"Suena otra cosa", L"Something else plays"), Tr(L"Silenciar", L"Mute"), Tr(L"Silenciar", L"Mute"), Tr(L"Silenciar", L"Mute"), Tr(L"Callado en Windows", L"Muted in Windows"), Tr(L"Sin altavoces", L"No speakers"), Tr(L"Callado ahora", L"Quiet for now")}; wide(say_ == 4 || say_ == 3 || say_ == 5 ? L"\xE767" : L"\xE74F", tells[std::clamp(say_, 0, 8)], false, FlipSound); wide(L"\xE9E9", Tr(L"Ajustes rápidos", L"Quick settings"), false, [] { P.drawer = true; });
            // A la derecha, los últimos: volver a uno es un clic.
            std::vector<std::wstring> was; for (auto& k : Recent()) if (k != id && std::any_of(P.items.begin(), P.items.end(), [&](auto& i) { return i.id == k; })) was.push_back(k); float tw = 124, th = 70; int fit = std::min((int)was.size(), std::clamp(int((r - x - 20) / (tw + 10)), 0, 4));
            if (fit) { float x0 = r - fit * (tw + 10) + 10, yy = y + 44 - th; Text(Tr(L"Últimos usados", L"Last used"), P.small_, {x0, yy - 22, r, yy - 4}, C(0xFFFFFF, .72f * a)); for (int k = 0; k < fit; k++) { auto w = was[k]; D2D1_RECT_F b{x0 + k * (tw + 10), yy, x0 + k * (tw + 10) + tw, yy + th}; int i = AddHit(b, [w] { Use(w); }); float hot = To(L"reciente" + std::to_wstring(k), P.hot == i ? 1.f : 0.f); Fill(b, 10, C(kInk, .6f * a)); if (auto p = ThumbOf(w)) Pic(p, b, b, 10, a * (.78f + .22f * hot), 1 + .05f * hot); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 10, C(0xFFFFFF, (.16f + .6f * hot) * a), 1 + hot); FocusRing(i, b, 10); } } }
    }
    float bar = std::max(kTop + 2, y1 - 14), stuck = To(L"pegada", y1 < kTop + 30 ? 1.f : 0.f); if (stuck > .01f) Fill({kNav, 0, P.w, bar + 48}, 0, C(kInk, .97f * stuck));
    std::vector<std::wstring> names{Tr(L"Todos", L"All"), Tr(L"Favoritos", L"Favourites"), Tr(L"Vídeos", L"Videos"), Tr(L"En directo", L"Live"), Tr(L"Imágenes", L"Pictures"), Tr(L"Creaciones", L"Creations")}; auto lists = CfgKeys(L"listas"); for (auto& n : lists) names.push_back(n); if (P.show >= (int)names.size()) P.show = 0; static bool tight = false; bool hunt = tight && (P.edit == L"#buscar" || !P.field[L"#buscar"].empty()); float room = P.busy ? r - 350 : r - (tight ? 460.f : 604.f); if (!P.naming.empty() && P.edit == L"#lista") { Field(L"#lista", Tr(L"Nombre de la lista", L"List name"), L"\xE8FD", {l, bar - 3, l + 260, bar + 33}); } else if (hunt) { Field(L"#buscar", Tr(L"Buscar", L"Search"), L"\xE721", {l, bar - 3, l + 280, bar + 33}); Mini(L"\xE711", L"nobuscar", {l + 288, bar - 3, l + 324, bar + 33}, true, [] { P.field[L"#buscar"].clear(); P.edit.clear(); P.scroll = 0; }); } else { if (!P.naming.empty()) RenameList(P.field[L"#lista"]); MoreChips(l, bar, room, names, P.show, L"ver", [](int k) { P.show = k; P.scroll = 0; }, [lists](int k) { if (k >= 6 && k - 6 < (int)lists.size()) ListMenu(lists[k - 6]); }, 6, Tr(L"Listas", L"Lists")); }
    if (P.busy) { float bx = r - 330; Text(Doing(), P.small_, {bx, bar - 2, r - 100, bar + 16}, C(kDim)); D2D1_RECT_F q{bx, bar + 20, r - 100, bar + 24}; Fill(q, 2, C(0xFFFFFF, .14f)); if (P.progress > 0) FillAcc({q.left, q.top, q.left + (q.right - q.left) * P.progress / 100.f, q.bottom}, 2); else { float w = (q.right - q.left - 50) * (.5f - .5f * std::cos((GetTickCount64() - P.since) / 700.f)); FillAcc({q.left + w, q.top, q.left + w + 50, q.bottom}, 2); SetTimer(P.wnd, 5, 110, nullptr); } Button(L"\xE711", Tr(L"Parar", L"Stop"), {r - 90, bar - 3, r, bar + 33}, false, StopAll); }
    else { float x = r; auto t = std::wstring(Tr(L"Añadir", L"Add")); float w = Width(t, P.mid) + 56; Button(L"\xE70D", L"", {x - 32, bar - 3, x, bar + 33}, false, [x, bar] { P.menu = {{L"\xE8E5", Tr(L"Elegir vídeos o imágenes", L"Choose videos or pictures"), Browse}, {L"\xE8B7", Tr(L"Añadir una carpeta entera", L"Add a whole folder"), Folder}, {L"\xE71B", Tr(L"Pegar un enlace", L"Paste a link"), PasteLink}, {L"\xE896", Tr(L"Traer de Wallpaper Engine o Lively", L"Bring from Wallpaper Engine or Lively"), OpenBring}}; ShowMenu(); P.menuAt = {x - 250, bar + 38}; }); TipOn((int)P.hits.size() - 1, L"anadir"); x -= 36; Button(L"\xE710", t, {x - w, bar - 3, x, bar + 33}, true, Browse); x -= w + 8; t = Tr(L"Pegar enlace", L"Paste link"); w = Width(t, P.mid) + 56; Button(L"\xE71B", t, {x - w, bar - 3, x, bar + 33}, false, PasteLink); x -= w + 8; { static const wchar_t* const g[] = {L"\xE80A", L"\xE739", L"\xE8A9"}; int m = std::clamp(CfgInt(L"rejilla", 0), 0, 2); Mini(g[m], L"rejilla", {x - 36, bar - 3, x, bar + 33}, true, [m] { CfgSet(L"rejilla", std::to_wstring((m + 1) % 3)); P.scroll = 0; static const wchar_t* const n[] = {Tr(L"Vista mosaico", L"Mosaic view"), Tr(L"Vista grande", L"Large view"), Tr(L"Vista compacta", L"Compact view")}; Say(n[(m + 1) % 3]); }); x -= 44; }
        Mini(L"\xE8CB", L"ordenar", {x - 36, bar - 3, x, bar + 33}, true, [x, bar] { P.menu.clear(); static const wchar_t* const n[] = {Tr(L"Por nombre", L"By name"), Tr(L"Lo último añadido, primero", L"Newest first"), Tr(L"Favoritos primero", L"Favourites first")}; for (int k = 0; k < 3; k++) P.menu.push_back({CfgInt(L"orden", 0) == k ? L"\xE73E" : L"", n[k], [k] { CfgSet(L"orden", std::to_wstring(k)); P.scroll = 0; Refresh(); }}); ShowMenu(); P.menuAt = {x - 200, bar + 38}; }); x -= 44;
        tight = x - 180 <= l + 560; if (!tight) Field(L"#buscar", Tr(L"Buscar", L"Search"), L"\xE721", {x - 176, bar - 3, x, bar + 33}); else if (!hunt) Mini(L"\xE721", L"buscarya", {x - 36, bar - 3, x, bar + 33}, true, [] { StartField(L"#buscar"); P.inBox = true; }); }
    float base = y1 + 38; if (float a = To(L"ofrece", P.notice && (P.notice == 3 || !Novice()) ? 1.f : 0.f); a > .01f) { P.clipTop = bar + 44; P.clipBottom = P.h; P.rt->PushAxisAlignedClip({kNav, bar + 44, P.w, P.h}, D2D1_ANTIALIAS_MODE_ALIASED); Notice({l, base + 2, r, base + 56}, a); P.rt->PopAxisAlignedClip(); base += 70 * a; }
    if (float a = To(L"primeros", Novice() ? 1.f : 0.f); a > .01f) { P.clipTop = bar + 44; P.clipBottom = P.h; P.rt->PushAxisAlignedClip({kNav, bar + 44, P.w, P.h}, D2D1_ANTIALIAS_MODE_ALIASED); size_t q = P.hits.size(); FirstSteps({l, base + 4, r, base + 148}, a); for (; q < P.hits.size(); q++) P.hits[q].scrolls = true; P.rt->PopAxisAlignedClip(); base += 162 * a; }
    if (Many()) { float before = base; P.rt->PushAxisAlignedClip({kNav, bar + 44, P.w, P.h}, D2D1_ANTIALIAS_MODE_ALIASED); if (before + 118 > bar + 44) { size_t q = P.hits.size(); Screens(l, r, before + 6); for (; q < P.hits.size(); q++) P.hits[q].scrolls = true; } P.rt->PopAxisAlignedClip(); base += 124; } Cards(l, r, base, bar + 46, P.h); ChosenBar();
}

// ---------- Página Ajustes ----------
static void PickApp() {      // programas con una ventana abierta ahora mismo
    P.menu.clear(); std::vector<std::wstring> seen; auto have = CfgKeys(L"parar");
    EnumWindows([](HWND w, LPARAM p) -> BOOL { auto& v = *(std::vector<std::wstring>*)p; int cloak = 0; DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloak, sizeof cloak); if (!IsWindowVisible(w) || cloak || !GetWindowTextLengthW(w) || GetWindow(w, GW_OWNER) || w == P.wnd) return TRUE;
        auto n = ProgramOf(w); if (!n.empty() && n != L"explorer.exe" && n != L"applicationframehost.exe" && n != L"textinputhost.exe" && std::find(v.begin(), v.end(), n) == v.end()) v.push_back(n); return TRUE; }, (LPARAM)&seen);
    for (auto& n : seen) if (std::find(have.begin(), have.end(), n) == have.end() && P.menu.size() < 14) P.menu.push_back({L"\xE71D", n.substr(0, n.find_last_of(L'.')), [n] { CfgPut(L"parar", n, L"1"); Tell(WMA_RELOAD); }});
    if (P.menu.empty()) { Say(Tr(L"Abre primero el programa y vuelve a pulsar aquí.", L"Open the app first, then press here again.")); return; } ShowMenu();
}
static int Cards_() {      // cuántas gráficas de verdad hay; se mira una vez
    static int n = 0; if (n || !P.dev) return n; Com<IDXGIDevice> d; Com<IDXGIAdapter> a; Com<IDXGIFactory1> f; if (FAILED(P.dev->QueryInterface(d.put())) || FAILED(d->GetAdapter(a.put())) || FAILED(a->GetParent(IID_PPV_ARGS(f.put())))) return n = 1;
    std::vector<LUID> seen; for (UINT k = 0; k < 16; k++) { Com<IDXGIAdapter1> q; DXGI_ADAPTER_DESC1 e; if (FAILED(f->EnumAdapters1(k, q.put()))) break; if (SUCCEEDED(q->GetDesc1(&e)) && !(e.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && std::none_of(seen.begin(), seen.end(), [&](auto& l) { return l.LowPart == e.AdapterLuid.LowPart && l.HighPart == e.AdapterLuid.HighPart; })) seen.push_back(e.AdapterLuid); } return n = std::max(1, (int)seen.size());
}
#include "aspecto.h"
static void Update(); static void LookNews();
static void Settings(float slide) {
    static const struct { const wchar_t *icon, *es, *en; } parts[] = {{L"\xE91B", L"Fondo", L"Wallpaper"}, {L"\xE945", L"Rendimiento", L"Performance"}, {L"\xE767", L"Sonido y ratón", L"Sound and mouse"}, {L"\xE770", L"Windows", L"Windows"}, {L"\xE790", L"Aspecto", L"Appearance"}, {L"\xE895", L"Actualizaciones", L"Updates"}};
    float l = kNav + kPad, r = P.w - kPad, top = kTop + 78, lw = 214, x = l + lw + 28, bottom = P.h - 18; Header(l, Tr(L"Ajustes", L"Settings"), Tr(L"Cada cambio se aplica al momento", L"Every change applies at once")); float sel = To(L"parte", float(P.part));
    FillAcc({l, top + sel * 48 + 8, l + 3.5f, top + sel * 48 + 36}, 2); for (int k = 0; k < 6; k++) { D2D1_RECT_F b{l, top + k * 48, l + lw, top + k * 48 + 44}; int i = AddHit(b, [k] { P.part = k; P.scroll = 0; P.anim[L"desplaza"] = 0; P.anim[L"hojea"] = 0; }); float hot = To(L"parte" + std::to_wstring(k), P.hot == i ? 1.f : 0.f), on = std::max(0.f, 1 - std::abs(sel - k)); Fill(b, 10, C(0xFFFFFF, .05f * hot + .07f * on)); Text(parts[k].icon, P.icon, {l + 16, b.top + 12, l + 40, b.bottom}, Mix(0x9AA0B2, kGlow, on), CENTER); Text(Tr(parts[k].es, parts[k].en), P.mid, {l + 52, b.top + 12, b.right, b.bottom}, Mix(0xC3C8D6, 0xFFFFFF, std::max(on, hot))); FocusRing(i, b, 10); }
    float in = To(L"hojea", 1.f), y0 = top - To(L"desplaza", P.scroll) + slide + (1 - in) * 14, y = y0 + 6; P.clipTop = top; P.clipBottom = bottom; P.rt->PushAxisAlignedClip({x, top, r, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); Fill({x, std::max(top, y0), r, std::min(bottom, y0 + To(L"alto" + std::to_wstring(P.part), P.tall))}, 16, C(0xFFFFFF, .045f)); size_t first = P.hits.size(); float a0 = x + 24, b0 = r - 24; bool start = true;
    auto row = [&](const std::wstring& name, const std::wstring& help, float room, void (*flip)()) -> float {      // nombre y ayuda a la izquierda; el mando va a la derecha, en el centro de la fila que se devuelve
        float w = b0 - a0 - room, h = std::max(66.f, 46 + (help.empty() ? 0.f : Tall(help, P.wrap, w))); if (!start) Fill({a0, y, b0, y + 1}, 0, C(0xFFFFFF, .07f)); start = false; if (flip) { D2D1_RECT_F b{x + 8, y + 3, r - 8, y + h - 2}; int i = AddHit(b, flip); Fill(b, 10, C(0xFFFFFF, .045f * To(L"fila" + name, P.hot == i ? 1.f : 0.f))); FocusRing(i, b, 10); }
        float t = help.empty() ? y + h / 2 - 11 : y + 12; Text(name, P.mid, {a0, t, a0 + w, t + 24}, C(kText)); if (!help.empty()) Text(help, P.wrap, {a0, t + 23, a0 + w, y + h}, C(kDim)); y += h; return y - h / 2; };
    auto sw = [&](int n) { auto& s = kSettings[n]; float cy = row(s.name, s.help, 76, s.flip); Switch(s, b0, cy); }; auto pad = [&](float h) { y += h; };
    if (P.part == 0) {
        float c = row(Tr(L"Fluidez", L"Smoothness"), Tr(L"30 es el punto ideal; 60 gasta más o menos el doble.", L"30 is the sweet spot; 60 uses about twice as much."), 330, nullptr); Speeds(b0 - 310, c - 19, 310);
        c = row(Tr(L"Cambiar de fondo solo", L"Change by itself"), Tr(L"Crea tus listas con clic derecho en un fondo.", L"Make your own lists by right-clicking a wallpaper."), 440, nullptr); Rotation(b0 - 420, c - 19, 420); auto boot = [] { CfgSet(L"rotar_inicio", CfgInt(L"rotar_inicio", 0) ? L"0" : L"1"); Tell(WMA_RELOAD); }; c = row(Tr(L"Cambiar al encender el PC", L"Change when the PC starts"), Tr(L"Uno distinto cada vez que lo enciendes o vuelve de la suspensión.", L"A different one each time it starts or wakes from sleep."), 76, boot); Toggle(L"rotainicio", CfgInt(L"rotar_inicio", 0) != 0, b0, c); if (CfgInt(L"rotar", 0) || CfgInt(L"rotar_inicio", 0)) { auto now = CfgGet(L"lista", L""); bool none = now.empty() && std::none_of(P.items.begin(), P.items.end(), [](auto& i) { return i.fav; }); c = row(Tr(L"Entre qué fondos", L"Among which wallpapers"), none ? Tr(L"Aún no tienes favoritos: mientras tanto, entre todos los animados.", L"You have no favourites yet: until then, among all the animated ones.") : CfgInt(L"horario", 0) ? Tr(L"Con «Día y noche» encendido, el cambio automático manda entre un turno y otro.", L"With \"Day and night\" on, automatic change rules between one shift and the next.") : L"", 300, nullptr); D2D1_RECT_F b{b0 - 250, c - 19, b0, c + 19}; int i = AddHit(b, [b, now] { P.menu.clear(); auto add = [&](const std::wstring& t, const std::wstring& v) { P.menu.push_back({now == v ? L"\xE73E" : L"", t, [v] { CfgSet(L"lista", v); }}); }; add(Tr(L"Tus favoritos", L"Your favourites"), L""); add(Tr(L"Todos los animados", L"All animated ones"), L"*"); for (auto& n : CfgKeys(L"listas")) add(n, n); ShowMenu(); P.menuAt = {b.left, b.bottom + 4}; }); Fill(b, 9, C(0xFFFFFF, P.hot == i ? .11f : .07f)); Text(now.empty() ? Tr(L"Tus favoritos", L"Your favourites") : now == L"*" ? Tr(L"Todos los animados", L"All animated ones") : now, P.mid, {b.left + 14, b.top + 9, b.right - 30, b.bottom}, C(kText)); Text(L"\xE70D", P.iconS, {b.right - 28, b.top + 13, b.right - 10, b.bottom}, C(kLabel), CENTER); FocusRing(i, b, 9); sw(14); }
        bool on = CfgInt(L"horario", 0) != 0; auto name = [](const wchar_t* k) { auto id = CfgGet(k, L""); return id.empty() ? std::wstring(L"—") : id.rfind(L"lista:", 0) == 0 ? Tr(L"la lista ", L"the list ") + id.substr(6) : TitleOf(id); }; c = row(Tr(L"Día y noche", L"Day and night"), on ? Tr(L"De día, ", L"By day, ") + name(L"fondo_dia") + Tr(L"; de noche, ", L"; at night, ") + name(L"fondo_noche") + L"." : std::wstring(Tr(L"Clic derecho en un fondo → Más opciones: «Usar de día» o «Usar de noche».", L"Right-click a wallpaper → More options: \"Use by day\" or \"Use at night\".")), on ? 390.f : 76.f, nullptr);
        if (on) { int i = AddHit({a0, y, a0 + 420, y + 30}, [] { CfgSet(L"horario", CfgInt(L"horario", 0) == 2 ? L"1" : L"2"); CfgSet(L"turno", L""); Tell(WMA_RELOAD); }); bool th = CfgInt(L"horario", 0) == 2; Text(th ? L"\xE73A" : L"\xE739", P.iconS, {a0, y + 6, a0 + 18, y + 26}, C(th ? kGlow : kLabel), CENTER); Text(Tr(L"Seguir el modo claro u oscuro de Windows en vez de las horas", L"Follow the Windows light or dark mode instead of the hours"), P.body, {a0 + 26, y + 3, a0 + 460, y + 26}, C(P.hot == i ? kText : kDim)); pad(38); }
        if (on && CfgInt(L"horario", 0) != 2) for (int n = 0; n < 2; n++) { auto key = n ? L"noche" : L"dia"; int at = CfgInt(key, n ? 1200 : 480); wchar_t t[16]; swprintf_s(t, L"%d:%02d", at / 60, at % 60); float q = b0 - 370 + n * 156.f, yy = c - 19; Fill({q, yy, q + 146, yy + 38}, 9, C(0xFFFFFF, .06f)); Text(n ? L"\xE708" : L"\xE706", P.iconS, {q + 38, yy + 13, q + 56, yy + 32}, C(kLabel), CENTER); Text(t, P.mid, {q + 54, yy + 9, q + 110, yy + 32}, C(kText), CENTER);
            for (int k = 0; k < 2; k++) { D2D1_RECT_F b{q + (k ? 112.f : 0.f), yy, q + (k ? 146.f : 34.f), yy + 38}; int i = AddHit(b, [key, at, k] { CfgSet(key, std::to_wstring((at + (k ? 30 : 1410)) % 1440)); CfgSet(L"turno", L""); Tell(WMA_RELOAD); }); Hear(b, std::wstring(n ? Tr(L"Noche: ", L"Night: ") : Tr(L"Día: ", L"Day: ")) + (k ? Tr(L"media hora más tarde", L"half an hour later") : Tr(L"media hora antes", L"half an hour earlier")), CENTER); if (P.hot == i) Fill(b, 9, C(0xFFFFFF, .08f)); Text(k ? L"\xE710" : L"\xE738", P.iconS, {b.left, b.top + 12, b.right, b.bottom}, C(kText), CENTER); FocusRing(i, b, 9); } }
        { D2D1_RECT_F b{b0 - 48, c - 19, b0 + 6, c + 19}; int i = AddHit(b, [on] { if (!on && CfgGet(L"fondo_dia", L"").empty() && CfgGet(L"fondo_noche", L"").empty()) { Say(Tr(L"Elige antes los fondos: clic derecho en uno → Más opciones.", L"Choose the wallpapers first: right-click one → More options.")); return; } CfgSet(L"horario", on ? L"0" : L"1"); CfgSet(L"turno", L""); Tell(WMA_RELOAD); }); Toggle(L"horario", on, b0, c); FocusRing(i, b, 9); }
        sw(2); sw(1); if (Many()) sw(13);
    } else if (P.part == 1) {
        float c0 = row(Tr(L"Perfil", L"Profile"), Tr(L"Lo ajusta todo de una vez. Después puedes cambiar lo que quieras.", L"Sets everything at once. You can change anything afterwards."), 420, nullptr); Segments(b0 - 400, c0 - 19, 400, 38, {Tr(L"Ahorro", L"Saver"), Tr(L"Equilibrado", L"Balanced"), Tr(L"Máxima calidad", L"Best quality")}, Profile(), SetProfile);
        sw(0); { int m = CfgInt(L"ausente", 0); float c1 = row(Tr(L"Descansar si no estás", L"Rest while you are away"), Tr(L"Sin tocar el ratón ni el teclado, se apaga y no gasta nada. Vuelve en cuanto tocas el PC.", L"With no mouse or keyboard activity it turns off and uses nothing. It returns as soon as you touch the PC."), 340, nullptr); Segments(b0 - 320, c1 - 19, 320, 38, {Tr(L"Nunca", L"Never"), L"5 min", L"15 min"}, !m ? 0 : m <= 5 ? 1 : 2, [](int k) { CfgSet(L"ausente", k == 1 ? L"5" : k == 2 ? L"15" : L"0"); Tell(WMA_RELOAD); }); }
        sw(11); { int m = std::clamp(CfgInt(L"bateria", 1), 0, 2); float c1 = row(Tr(L"Con batería", L"On battery"), Tr(L"En un portátil sin enchufar, o con el ahorro de batería de Windows.", L"On an unplugged laptop, or with the Windows battery saver on."), 350, nullptr); Segments(b0 - 330, c1 - 19, 330, 38, {Tr(L"Parar", L"Stop"), Tr(L"Más lento", L"Slower"), Tr(L"Seguir", L"Keep on")}, m == 1 ? 0 : m == 2 ? 1 : 2, [](int k) { CfgSet(L"bateria", k == 0 ? L"1" : k == 1 ? L"2" : L"0"); Tell(WMA_RELOAD); }); }
        { float c1 = row(Tr(L"Nitidez del dibujo", L"Drawing detail"), Tr(L"Para escenas, creaciones y 3D. «Automática» baja un poco si la gráfica va justa; «Máxima» dibuja en 4K de verdad y gasta más.", L"For scenes, creations and 3D. \"Automatic\" eases off if the graphics card struggles; \"Maximum\" draws in true 4K and uses more."), 350, nullptr); Segments(b0 - 330, c1 - 19, 330, 38, {Tr(L"Automática", L"Automatic"), Tr(L"Hasta 1440p", L"Up to 1440p"), Tr(L"Máxima", L"Maximum")}, std::clamp(CfgInt(L"calidad", 0), 0, 2), [](int k) { CfgSet(L"calidad", std::to_wstring(k)); Tell(WMA_TUNE); }); }
        if (Cards_() > 1) { float c1 = row(Tr(L"Qué gráfica usar", L"Which graphics card"), Tr(L"Este PC tiene más de una. «La que menos gasta» deja dormida a la potente.", L"This PC has more than one. \"Lightest\" lets the powerful one sleep."), 410, nullptr); Segments(b0 - 390, c1 - 19, 390, 38, {Tr(L"Automática", L"Automatic"), Tr(L"La que menos gasta", L"Lightest"), Tr(L"La más potente", L"Fastest")}, std::clamp(CfgInt(L"grafica", 0), 0, 2), [](int k) { CfgSet(L"grafica", std::to_wstring(k)); Tell(WMA_RELOAD); Tell(WMA_TUNE); }); }
        auto apps = CfgKeys(L"parar"); float c = row(Tr(L"Según el programa", L"Depending on the app"), Tr(L"Mientras uses los que elijas, el fondo se para o solo se calla. Pulsa en uno para cambiarlo.", L"While you use the ones you choose, the wallpaper stops or just goes quiet. Click one to change it."), 150, nullptr); Button(L"\xE710", Tr(L"Añadir", L"Add"), {b0 - 120, c - 19, b0, c + 19}, false, PickApp);
        if (!apps.empty()) { float q = a0; for (auto& a : apps) { auto t = a.substr(0, a.find_last_of(L'.')); float w = Width(t, P.body) + 42; if (q + w > b0) { q = a0; pad(40); } D2D1_RECT_F b{q, y, q + w, y + 32}; bool quiet = CfgIn(L"parar", a) == L"2"; int i = AddHit(b, [a, b, quiet] { auto set = [a](const wchar_t* v) { CfgPut(L"parar", a, v); Tell(WMA_RELOAD); }; P.menu = {{quiet ? L"" : L"\xE73E", Tr(L"Parar el fondo", L"Stop the wallpaper"), [set] { set(L"1"); }}, {quiet ? L"\xE73E" : L"", Tr(L"Solo callar su sonido", L"Only mute its sound"), [set] { set(L"2"); }}, {L"\xE711", Tr(L"Quitar de la lista", L"Remove from the list"), [set] { set(nullptr); }}}; ShowMenu(); P.menuAt = {b.left, b.bottom + 4}; }); Fill(b, 16, C(0xFFFFFF, P.hot == i ? .13f : .07f)); Text(t, P.body, {q + 13, y + 6, q + w - 26, y + 30}, C(kText)); Text(quiet ? L"\xE74F" : L"\xE769", P.iconS, {q + w - 28, y + 10, q + w - 8, y + 30}, C(kLabel), CENTER); FocusRing(i, b, 16); q += w + 8; } pad(46); }
    } else if (P.part == 2) {
        sw(18); if (SoundOn()) { int v = std::clamp(CfgInt(L"volumen", 50), 0, 100); float c = row(Tr(L"Volumen", L"Volume"), SoundSaid(P.heard), 320, nullptr); Slider(L"", std::to_wstring(v) + L" %", b0 - 300, c - 32, 300, v / 100.f, false, [](float t) { PutVolume(int(std::lround(t * 100))); Tune(); SoundSoon(); }); sw(21); int m = std::clamp(CfgInt(L"cede", 1), 0, 2); c = row(Tr(L"Si suena otra cosa", L"When something else plays"), Tr(L"Tu música, un vídeo o una llamada.", L"Your music, a video or a call."), 350, nullptr); Segments(b0 - 330, c - 19, 330, 38, {Tr(L"Callar", L"Mute"), Tr(L"Bajar", L"Lower"), Tr(L"Igual", L"Same")}, m == 1 ? 0 : m == 2 ? 1 : 2, [](int k) { CfgSet(L"cede", k == 0 ? L"1" : k == 1 ? L"2" : L"0"); Tune(); }); } sw(17); sw(20);
    } else if (P.part == 3) { for (int n : {3, 12, 16, 15, 4, 5, 6, 7, 8, 9}) sw(n); }
    else if (P.part == 5) {
        if (!P.news) LookNews(); bool has = Newer(P.newer); float c = row(Tr(L"Tienes la ", L"You have ") + std::wstring(APP_VERSION), has ? Tr(L"Ya está la ", L"Version ") + P.newer + Tr(L". Se pone en unos segundos y conserva tus fondos y ajustes.", L" is out. It takes a few seconds and keeps your wallpapers and settings.") : P.news == 1 ? Tr(L"Mirando si hay una versión nueva…", L"Looking for a new version…") : P.news == 2 ? Tr(L"Es la última versión.", L"It is the latest version.") : Tr(L"No se ha podido mirar. Comprueba tu conexión.", L"Could not check. See if you are online."), 260, nullptr);
        Button(has ? L"\xE896" : L"\xE895", has ? Tr(L"Actualizar a la ", L"Update to ") + P.newer : std::wstring(Tr(L"Buscar ahora", L"Check now")), {b0 - 230, c - 19, b0, c + 19}, has, has ? Update : LookNews, true); sw(22);
    }
    else {
        Appearance(a0, b0, y, row); float c = row(Tr(L"Tus fondos en Inicio", L"Your wallpapers in Home"), Tr(L"También se cambia con el botón junto al buscador.", L"The button next to the search box changes it too."), 380, nullptr); Segments(b0 - 360, c - 19, 360, 38, {Tr(L"Mosaico", L"Mosaic"), Tr(L"Grandes", L"Large"), Tr(L"Compactos", L"Compact")}, std::clamp(CfgInt(L"rejilla", 0), 0, 2), [](int k) { CfgSet(L"rejilla", std::to_wstring(k)); });
    }
    P.tall = y - y0 + 6; P.maxScroll = std::max(0.f, P.tall - (bottom - top)); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); for (size_t i = first; i < P.hits.size(); i++) P.hits[i].scrolls = true; if (in < .99f) Fill({x, top, r, bottom}, 16, C(kInk, (1 - in) * .8f)); P.rt->PopAxisAlignedClip();
}

// ---------- Galería ----------
// Todo lo de internet va en otros hilos y solo mientras esta página está abierta. En cola quedan las miniaturas que se ven.
static struct { SRWLOCK lock = SRWLOCK_INIT; std::vector<Shared> want; std::vector<std::wstring> asked; HANDLE wake = nullptr; } N;
enum { NET_INDEX, NET_THUMB, NET_OWNER, NET_GONE, NET_COUNTS, NET_FOUND, NET_NEWS };
struct Index { std::vector<Shared> all; std::wstring newer; bool ok; };
struct Sent { Upload u; std::wstring id, error; bool ok; };
static const wchar_t* const kTags[][2] = {{L"Anime", L"Anime"}, {L"Naturaleza", L"Nature"}, {L"Espacio", L"Space"}, {L"Ciudad", L"City"}, {L"Abstracto", L"Abstract"}, {L"Juegos", L"Games"}, {L"Cine y series", L"Film and TV"}, {L"Dibujo", L"Artwork"}, {L"Ciencia ficción", L"Sci-fi"}, {L"Fantasía", L"Fantasy"}, {L"Coches", L"Cars"}, {L"Animales", L"Animals"}, {L"Música", L"Music"}, {L"Retro", L"Retro"}, {L"Minimalista", L"Minimal"}, {L"Relajante", L"Relaxing"}, {L"Otros", L"Other"}};      // hasta tres por fondo, separadas por comas
static bool Tagged(const Shared& g, int k) { return (L"," + g.tag + L",").find(L"," + std::wstring(kTags[k][0]) + L",") != g.tag.npos; }
static std::wstring TagsOf(const Shared& g) { std::wstring r; for (int k = 0; k < (int)std::size(kTags); k++) if (Tagged(g, k)) r += (r.empty() ? L"" : L", ") + std::wstring(Tr(kTags[k][0], kTags[k][1])); return r.empty() ? g.tag : r; }
static const wchar_t* const kLicenses[] = {L"CC BY 4.0", L"CC BY-NC 4.0", L"CC0"};

static void Thumbs(const Shared& s) {
    if (std::find(N.asked.begin(), N.asked.end(), s.id) != N.asked.end()) return; N.asked.push_back(s.id); AcquireSRWLockExclusive(&N.lock); N.want.push_back(s); ReleaseSRWLockExclusive(&N.lock);
    if (!N.wake) { N.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); for (int k = 0; k < 3; k++) CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { for (;;) { Shared n; bool more; AcquireSRWLockExclusive(&N.lock); if (!N.want.empty()) { n = N.want.back(); N.want.pop_back(); } more = !N.want.empty(); ReleaseSRWLockExclusive(&N.lock); if (more) SetEvent(N.wake); if (n.id.empty()) { WaitForSingleObject(N.wake, INFINITE); continue; } auto p = GalleryThumb(n); PostMessageW(P.wnd, WMA_NET, NET_THUMB, (LPARAM)new std::wstring(p.empty() ? L"" : n.id + L"|" + p)); } }, nullptr, 0, nullptr)); }
    SetEvent(N.wake);
}
static void Newest() { P.newer = CfgGet(L"nueva", L""); if (Newer(P.newer) && CfgGet(L"luego", L"") != P.newer) P.notice = 3; Repaint(); }      // «Ahora no» vale para esa versión; en Ajustes sigue estando
static void LookNews() { if (P.news == 1) return; P.news = 1; Repaint(); CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { PostMessageW(P.wnd, WMA_NET, NET_NEWS, LookNew(false)); return 0; }, nullptr, 0, nullptr)); }
static void LoadShop() {
    if (P.shopState == 1) return; bool ask = !P.shopState; P.shopState = 1; N.asked.clear(); CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { auto i = new Index; i->ok = GalleryIndex(i->all, i->newer); auto n = new Index{i->all, L"", true}; PostMessageW(P.wnd, WMA_NET, NET_INDEX, (LPARAM)i); GalleryCounts(n->all); PostMessageW(P.wnd, WMA_NET, NET_COUNTS, (LPARAM)n); return 0; }, nullptr, 0, nullptr));
    if (ask) CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { PostMessageW(P.wnd, WMA_NET, NET_OWNER, GalleryOwner()); return 0; }, nullptr, 0, nullptr));
}
static std::vector<std::wstring> Mine() { std::vector<std::wstring> v; for (auto& i : P.items) if ((i.id.rfind(L"video:", 0) == 0 || IsPicture(i.id) || IsCreation(i.id)) && CfgIn(L"autores", i.id).empty()) { if (IsCreation(i.id)) { Creation c; if (!ReadCreation(CreationPath(i.id.substr(7)), c) || c.layers[0].style() == 5) continue; } v.push_back(i.id); } return v; }
static void Share(const std::wstring& id) {
    if (P.share.empty()) P.mine = Mine(); if (std::find(P.mine.begin(), P.mine.end(), id) == P.mine.end()) { Say(Tr(L"Las creaciones con un vídeo de fondo todavía no se pueden compartir.", L"Creations with a video background can't be shared yet.")); return; }
    P.share = id; P.page = PAGE_GALLERY; P.scroll = 0; P.field[L"#titulo"] = TitleOf(id); if (P.field[L"#autor"].empty()) P.field[L"#autor"] = CfgGet(L"firma", L""); P.giveMine = false; P.giveSound = false; if (!P.shopState) LoadShop(); Repaint();
}
static std::wstring GivenTags() { std::wstring r; for (int k = 0; k < (int)std::size(kTags); k++) if (P.giveTag >> k & 1) r += (r.empty() ? L"" : L",") + std::wstring(kTags[k][0]); return r.empty() ? kTags[std::size(kTags) - 1][0] : r; }
static void Publish() {
    EndEdit(true); auto t = P.field[L"#titulo"], a = P.field[L"#autor"]; if (t.empty() || a.empty()) { Say(Tr(L"Falta el título o el nombre del autor.", L"The title or the author name is missing.")); return; }
    if (!P.giveMine) { Say(Tr(L"Marca la casilla: solo se comparte lo que es tuyo o tienes permiso para compartir.", L"Tick the box: only share what is yours or you are allowed to share.")); return; } 
    if (P.owner && MessageBoxW(P.wnd, (Tr(L"«", L"\"") + t + Tr(L"» quedará a la vista de cualquiera en internet, con el autor «", L"\" will be visible to anyone on the internet, with the author \"") + a + Tr(L"».\n\n¿Publicarlo?", L"\".\n\nPublish it?")).c_str(), Tr(L"Compartir en la galería", L"Share in the gallery"), MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    CfgSet(L"firma", a); auto s = std::make_shared<Sent>(Sent{{P.share, t, a, GivenTags(), kLicenses[P.giveLicense], P.giveSound}, L"", L"", false}); auto k = new Task; k->name = t; k->step = STEP_CLEAN;
    if (!P.owner) {      // quien no es el dueño lo propone: la copia limpia queda lista y la página de GitHub se abre con todo escrito
        k->work = [s](Task* t) { s->id = GalleryPack(s->u, Report, t, t->stop, s->error); };
        k->done = [s](Task*) { if (s->id.empty()) { Say(s->error); return; } P.share.clear(); Go(GalleryAsk(s->u)); Go(L"/select,\"" + s->id + L"\""); Say(Tr(L"Casi está: arrastra el archivo de la carpeta a la página que se ha abierto y envíala.", L"Almost there: drag the file from the folder onto the page that opened and submit it.")); }; Enqueue(k); return;
    }
    k->work = [s](Task* t) { s->ok = GalleryPut(s->u, Report, t, t->stop, s->error); };
    k->done = [s](Task*) { if (!s->ok) { Say(s->error); return; } P.share.clear(); Say(Tr(L"¡Publicado! En unos minutos lo verá todo el mundo.", L"Published! Everyone will see it in a few minutes.")); LoadShop(); }; Enqueue(k);
}
static void Withdraw(const Shared& g) {
    if (MessageBoxW(P.wnd, (Tr(L"¿Retirar «", L"Remove \"") + g.title + Tr(L"» de la galería?\nQuien ya lo tenga lo conserva.", L"\" from the gallery?\nAnyone who already has it keeps it.")).c_str(), Tr(L"Retirar de la galería", L"Remove from the gallery"), MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    Say(Tr(L"Retirándolo…", L"Removing it…")); CloseHandle(CreateThread(nullptr, 0, [](void* p) -> DWORD { auto s = (Sent*)p; s->ok = GalleryDrop(s->id, s->error); PostMessageW(P.wnd, WMA_NET, NET_GONE, (LPARAM)s); return 0; }, new Sent{{}, g.id, L"", false}, 0, nullptr));
}
static void Arrived(int what, LPARAM lp) {
    if (what == NET_INDEX) { auto i = (Index*)lp; P.shopState = i->ok ? 2 : 3; P.shop = std::move(i->all); delete i; }
    else if (what == NET_NEWS) { P.news = lp ? 3 : 2; Newest(); }
    else if (what == NET_COUNTS) { auto i = (Index*)lp; for (auto& g : P.shop) for (auto& n : i->all) if (n.id == g.id) g.used = n.used; delete i; }
    else if (what == NET_OWNER) P.owner = lp != 0;
    else if (what == NET_FOUND) { auto f = (std::pair<std::vector<Found>, int>*)lp; P.found = std::move(f->first); P.other = f->second; P.looked = true; for (auto it = P.pics.begin(); it != P.pics.end();) it = it->first.rfind(L"otro:", 0) == 0 ? P.pics.erase(it) : std::next(it); MarkFound(); for (auto& x : P.found) x.take = !x.have && !x.scene; delete f; }
    else if (what == NET_THUMB) { auto s = (std::wstring*)lp; auto c = s->find(L'|'); N.asked.erase(std::remove(N.asked.begin(), N.asked.end(), s->substr(0, c)), N.asked.end()); if (c != s->npos && Target()) { Com<IWICBitmapDecoder> d; P.wic->CreateDecoderFromFilename(s->c_str() + c + 1, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put()); Decode(d, P.pics[s->substr(0, c)]); } delete s; }
    else { auto s = (Sent*)lp; if (!s->ok) Say(s->error); else { Say(Tr(L"Retirado.", L"Removed.")); P.shop.erase(std::remove_if(P.shop.begin(), P.shop.end(), [&](auto& g) { return g.id == s->id; }), P.shop.end()); } delete s; }
    Repaint();
}
static void Get(const Shared& g, bool quiet = false) {
    if (P.busy && P.busy->key == g.id) return; for (auto t : P.queue) if (t->key == g.id) return;
    auto id = CfgIn(L"galeria", g.id); if (!id.empty() && std::any_of(P.items.begin(), P.items.end(), [&](auto& i) { return i.id == id; })) { Use(id); Say(Tr(L"Puesto.", L"In use.")); return; }
    auto j = std::make_shared<Job>(); j->src = g.title; j->from = g; j->quiet = quiet; Import(j);
}
static std::wstring Weight(ULONGLONG b) { wchar_t t[32]; swprintf_s(t, b < 1048576 ? L"%.0f KB" : L"%.0f MB", b < 1048576 ? std::ceil(b / 1024.) : b / 1048576.); return t; }
static void ShareForm(float l, float r, float y) {
    float cw = (r - l) * .40f; D2D1_RECT_F b{l, y, r, y + 524}; Box(b); float x = l + 24; D2D1_RECT_F img{x, y + 24, x + cw - 24, y + 24 + (cw - 24) * 9 / 16}; Fill(img, 12, C(0xFFFFFF, .05f)); Picture(ThumbOf(P.share), img, img, 12); float yy = img.bottom + 14;
    auto& all = P.mine; if (all.size() > 1) for (int k = 0; k < 2; k++) { float bw = (img.right - img.left - 10) / 2; Button(k ? L"\xE76C" : L"\xE76B", k ? Tr(L"Siguiente", L"Next") : Tr(L"Anterior", L"Previous"), {x + k * (bw + 10), yy, x + k * (bw + 10) + bw, yy + 38}, false, [k] { auto& all = P.mine; auto i = std::find(all.begin(), all.end(), P.share) - all.begin(); auto id = all[size_t(i + (k ? 1 : (int)all.size() - 1)) % all.size()]; EndEdit(true); Share(id); }); }
    Text(Tr(L"Se sube una copia nueva y limpia: sin ubicación, sin el nombre de tu archivo y sin ningún dato tuyo ni de tu equipo. Solo se verá lo que escribas aquí.", L"A fresh, clean copy is uploaded: no location, no file name and nothing about you or your PC. Only what you type here will be seen."), P.wrap, {x, yy + 52, img.right, yy + 140}, C(kDim));
    x = img.right + 28; float w = r - 24 - x; yy = y + 22; auto label = [&](const wchar_t* t) { Text(t, P.body, {x, yy, x + w, yy + 22}, C(kLabel)); yy += 25; };
    float half = (w - 14) / 2; Text(Tr(L"Autor", L"Author"), P.body, {x + half + 14, yy, x + w, yy + 22}, C(kLabel)); label(Tr(L"Título", L"Title")); Field(L"#titulo", Tr(L"Ponle un nombre", L"Give it a name"), nullptr, {x, yy, x + half, yy + 38}); Field(L"#autor", Tr(L"Tu nombre o apodo", L"Your name or nickname"), nullptr, {x + half + 14, yy, x + w, yy + 38}); yy += 52;
    label(Tr(L"Categorías, hasta tres", L"Categories, up to three"));
    { float q = x; for (int k = 0; k < (int)std::size(kTags); k++) { auto t = Tr(kTags[k][0], kTags[k][1]); float tw = Width(t, P.body) + 24; if (q + tw > x + w) { q = x; yy += 37; } D2D1_RECT_F c{q, yy, q + tw, yy + 31}; bool is = P.giveTag >> k & 1; int i = AddHit(c, [k] { int n = 0; for (int b = 0; b < (int)std::size(kTags); b++) n += P.giveTag >> b & 1; if (!(P.giveTag >> k & 1) && n >= 3) { Say(Tr(L"Tres como mucho: quita alguna antes.", L"Three at most: remove one first.")); return; } P.giveTag ^= 1 << k; }); float on = To(L"da" + std::to_wstring(k), is ? 1.f : 0.f); Fill(c, 15.5f, C(0xFFFFFF, P.hot == i ? .12f : .065f)); FillAcc(c, 15.5f, on); Text(t, P.body, {q, yy + 5, q + tw, yy + 29}, Mix(0xC3CADE, kOn, on), CENTER); FocusRing(i, c, 15.5f); q += tw + 7; } yy += 44; }
    label(Tr(L"Qué pueden hacer los demás con él", L"What others may do with it")); Segments(x, yy, w, 34, {Tr(L"Usarlo citándote", L"Use, crediting you"), Tr(L"Citándote, sin vender", L"Credit, non-commercial"), Tr(L"Lo que quieran", L"Anything")}, P.giveLicense, [](int k) { P.giveLicense = k; }); yy += 50;
    auto tick = [&](const wchar_t* key, const wchar_t* text, bool on, void (*flip)()) { D2D1_RECT_F c{x - 6, yy, x + w + 6, yy + 40}; int i = AddHit(c, flip); if (P.hot == i) Fill(c, 9, C(0xFFFFFF, .05f)); Text(text, P.body, {x, yy + 10, x + w - 56, yy + 32}, C(kText)); Toggle(key, on, x + w, yy + 20); FocusRing(i, c, 9); yy += 42; };
    if (P.share.rfind(L"video:", 0) == 0) tick(L"consonido", Tr(L"Incluir su sonido", L"Include its sound"), P.giveSound, [] { P.giveSound = !P.giveSound; }); tick(L"esmio", Tr(L"Es mío o tengo permiso para compartirlo", L"It is mine or I am allowed to share it"), P.giveMine, [] { P.giveMine = !P.giveMine; }); yy += 8;
    Button(L"\xE711", Tr(L"Cancelar", L"Cancel"), {x, yy, x + 130, yy + 42}, false, [] { EndEdit(true); P.share.clear(); }); Button(L"\xE72D", P.owner ? Tr(L"Publicar", L"Publish") : Tr(L"Proponer", L"Suggest"), {x + w - 190, yy, x + w, yy + 42}, true, Publish);
}
// Las ideas de Light Creator, listas para poner: vienen dentro del programa, así que la galería tiene algo bueno también sin internet.
static int Ideas(); static std::wstring IdeaName(int k); static std::shared_ptr<const Creation> IdeaDoc(int k); static void PutIdea(int k);
static float House(float l, float r, float y) {      // devuelve dónde acaba
    std::vector<int> V; for (int k = 0; k < Ideas(); k++) if (Match(IdeaName(k), P.field[L"#galeria"])) V.push_back(k); if (V.empty()) return y;
    Text(Tr(L"De la casa", L"House collection"), P.head, {l, y, r, y + 26}, C(kText)); Text(Tr(L"Ya vienen con el programa: un clic y puestos. Después puedes cambiarlos en Light Creator.", L"They come with the app: one click and they're on. You can change them later in Light Creator."), P.body, {l, y + 26, r, y + 48}, C(kDim)); y += 60;
    float gap = 15; int cols = std::max(1, int((r - l + gap) / (222 + gap))); float cw = (r - l - gap * (cols - 1)) / cols, ch = cw * 9 / 16 + 24; for (int n = 0; n < (int)V.size(); n++) { int k = V[n]; float x = l + n % cols * (cw + gap), q = y + n / cols * (ch + 14); Tile({x, q, x + cw, q + ch}, L"idea" + std::to_wstring(k), IdeaName(k), [k] { return IdeaDoc(k); }, [k] { PutIdea(k); }); }
    return y + (int(V.size()) + cols - 1) / cols * (ch + 14);
}
static void Gallery(float slide) {
    float l = kNav + kPad, r = P.w - kPad, top = kTop + 78, bottom = P.h - 14; if (!P.shopState) LoadShop();
    Header(l, Tr(L"Galería", L"Gallery"), P.share.empty() ? Tr(L"Fondos compartidos por la gente, y los de la casa", L"Wallpapers shared by people, and the house collection") : Tr(L"Comparte uno de tus fondos con todo el mundo", L"Share one of your wallpapers with everyone"), r - 310);
    if (P.busy) Progress(r);
    else if (P.share.empty()) { if (P.shopState > 1) { Mini(L"\xE72C", L"recarga", {r - 250, kTop + 12, r - 212, kTop + 50}, true, LoadShop); Button(L"\xE72D", Tr(L"Compartir uno", L"Share one"), {r - 200, kTop + 12, r, kTop + 50}, true, [] { auto all = Mine(); if (all.empty()) Say(Tr(L"Añade antes un vídeo o una imagen tuya, o crea un fondo en «Crear».", L"Add one of your videos or pictures first, or make a wallpaper in Create.")); else Share(std::find(all.begin(), all.end(), P.current) != all.end() ? P.current : all[0]); }); } }
    if (!P.share.empty()) { P.maxScroll = std::max(0.f, 532 - (bottom - top)); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); P.clipTop = top - 6; P.clipBottom = bottom; P.rt->PushAxisAlignedClip({l - 10, top - 6, r + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); size_t n = P.hits.size(); ShareForm(l, r, top - To(L"desplaza", P.scroll) + slide); for (; n < P.hits.size(); n++) P.hits[n].scrolls = true; P.rt->PopAxisAlignedClip(); return; }
    if (P.shop.empty() || P.shopState == 3) {      // sin la lista de internet: se dice por qué, y debajo lo que ya se tiene
        bool bad = P.shopState == 3, wait = P.shopState == 1; float sc = To(L"desplaza", P.scroll), y = top - sc + slide; P.clipTop = top - 6; P.clipBottom = bottom; P.rt->PushAxisAlignedClip({l - 10, top - 6, r + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); D2D1_RECT_F b{l, y, r, y + 64}; Box(b); Text(wait ? L"\xE895" : bad ? L"\xEB55" : L"\xE8F1", P.icon, {l + 18, y + 21, l + 44, y + 46}, C(kLabel), CENTER);
        Text(wait ? Tr(L"Cargando la galería…", L"Loading the gallery…") : bad ? Tr(L"No se puede abrir la galería", L"The gallery cannot be opened") : Tr(L"Todavía no hay fondos", L"No wallpapers yet"), P.mid, {l + 58, y + 11, r - 170, y + 34}, C(kText)); Text(wait ? Tr(L"Un momento.", L"One moment.") : bad ? Tr(L"Comprueba tu conexión a internet.", L"Check your internet connection.") : Tr(L"Los que se compartan aparecerán aquí.", L"The ones that get shared will show up here."), P.body, {l + 58, y + 33, r - 170, y + 56}, C(kDim));
        if (bad) Button(L"\xE72C", Tr(L"Reintentar", L"Try again"), {r - 158, y + 12, r - 14, y + 52}, false, LoadShop, true); y = House(l, r, y + 86); P.rt->PopAxisAlignedClip(); P.maxScroll = std::max(0.f, y + sc - slide - bottom + 8); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); return;
    }
    std::vector<std::wstring> names{Tr(L"Todos", L"All")}; std::vector<int> has; for (int k = 0; k < (int)std::size(kTags); k++) if (std::any_of(P.shop.begin(), P.shop.end(), [k](auto& g) { return Tagged(g, k); })) { has.push_back(k); names.push_back(Tr(kTags[k][0], kTags[k][1])); }
    P.tag = std::min(P.tag, (int)has.size());
    MoreChips(l, top - 4, r - 506, names, P.tag, L"cat", [](int k) { P.tag = k; P.scroll = 0; });
    static const wchar_t* const sifts[] = {Tr(L"Solo vídeos", L"Videos only"), Tr(L"Solo imágenes", L"Pictures only"), Tr(L"Solo creaciones", L"Creations only"), Tr(L"En 4K", L"In 4K"), Tr(L"Con sonido", L"With sound"), Tr(L"Que no tengo", L"That I don't have")};
    { int n = 0; for (int k = 0; k < 6; k++) n += P.sift >> k & 1; D2D1_RECT_F b{r - 492, top - 5, r - 376, top + 29}; int i = AddHit(b, [b] { P.menu.clear(); for (int k = 0; k < 6; k++) P.menu.push_back({P.sift >> k & 1 ? L"\xE73E" : L"", sifts[k], [k] { P.sift ^= 1 << k; if (k < 3 && P.sift >> k & 1) P.sift &= ~7 | 1 << k; P.scroll = 0; }}); if (P.sift) P.menu.push_back({L"\xE711", Tr(L"Quitar filtros", L"Clear filters"), [] { P.sift = 0; }}); ShowMenu(); P.menuAt = {b.left, b.bottom + 4}; }); if (n) Fill(b, 9, C(kAcc, .30f)); else Fill(b, 9, C(0xFFFFFF, P.hot == i ? .11f : .07f)); Text(L"\xE71C", P.iconS, {b.left + 10, b.top + 11, b.left + 30, b.bottom}, C(kLabel), CENTER); Text(Tr(L"Filtros", L"Filters") + (n ? L" (" + std::to_wstring(n) + L")" : std::wstring()), P.body, {b.left + 34, b.top + 7, b.right - 4, b.bottom}, C(kText)); FocusRing(i, b, 9); }
    Field(L"#galeria", Tr(L"Buscar", L"Search"), L"\xE721", {r - 190, top - 5, r, top + 29});
    static const wchar_t* const sorts[] = {Tr(L"Recientes", L"Newest"), Tr(L"Más descargados", L"Most downloaded"), Tr(L"Más ligeros", L"Lightest")};
    { D2D1_RECT_F b{r - 366, top - 5, r - 200, top + 29}; int i = AddHit(b, [b] { P.menu.clear(); for (int k = 0; k < 3; k++) P.menu.push_back({P.sort == k ? L"\xE73E" : L"", sorts[k], [k] { P.sort = k; P.scroll = 0; }}); ShowMenu(); P.menuAt = {b.left, b.bottom + 4}; }); Fill(b, 9, C(0xFFFFFF, P.hot == i ? .11f : .07f)); Text(sorts[P.sort], P.body, {b.left + 12, b.top + 7, b.right - 26, b.bottom}, C(kText)); Text(L"\xE70D", P.iconS, {b.right - 26, b.top + 11, b.right - 8, b.bottom}, C(kLabel), CENTER); FocusRing(i, b, 9); }
    top += 44; auto kindName = [](const Shared& g) { return g.kind == L"video" ? Tr(L"Vídeo", L"Video") : g.kind == L"creado" ? Tr(L"Creación animada", L"Animated creation") : Tr(L"Imagen", L"Picture"); };
    std::vector<int> V; for (int k = 0; k < (int)P.shop.size(); k++) { auto& g = P.shop[k]; if (((P.sift & 1) && g.kind != L"video") || ((P.sift & 2) && g.kind != L"imagen") || ((P.sift & 4) && g.kind != L"creado") || ((P.sift & 8) && g.h < 2160 && g.w < 3840) || ((P.sift & 16) && !g.soundBytes) || ((P.sift & 32) && !CfgIn(L"galeria", g.id).empty())) continue; if ((!P.tag || Tagged(g, has[P.tag - 1])) && Match(g.title + L" " + g.author + L" " + g.tag + L" " + kindName(g), P.field[L"#galeria"])) V.push_back(k); }
    if (P.sort == 1) std::stable_sort(V.begin(), V.end(), [](int a, int b) { return P.shop[a].used > P.shop[b].used; }); if (P.sort == 2) std::stable_sort(V.begin(), V.end(), [](int a, int b) { return P.shop[a].bytes < P.shop[b].bytes; });
    auto pick = std::find_if(P.shop.begin(), P.shop.end(), [](auto& g) { return g.id == P.pick; }); float R = r; if (pick != P.shop.end()) R = r - std::clamp((r - l) * .32f, 250.f, 330.f) - 16;      // con uno elegido, su ficha ocupa la derecha
    auto have = [](const Shared& g) { auto id = CfgIn(L"galeria", g.id); return !id.empty() && std::any_of(P.items.begin(), P.items.end(), [&](auto& i) { return i.id == id; }); };
    auto doing = [](const Shared& g) -> std::wstring { if (P.busy && P.busy->key == g.id) return P.progress > 0 ? std::to_wstring(P.progress) + L" %" : Tr(L"Descargando…", L"Downloading…"); for (auto t : P.queue) if (t->key == g.id) return Tr(L"En cola", L"Queued"); return L""; };
    auto facts = [](const Shared& g) { return g.author + L" · " + (g.kind == L"creado" ? Tr(L"Creación · ", L"Creation · ") : g.h >= 2160 ? L"4K · " : g.h >= 1080 ? L"HD · " : L"") + (g.kind == L"video" ? std::to_wstring(g.seconds) + L" s · " : std::wstring()) + Weight(g.bytes + g.soundBytes) + (g.soundBytes ? L" · ♪" : L"") + (g.used > 0 ? L" · ↓ " + std::to_wstring(g.used) : L""); };
    auto more = [](const Shared& g) { P.menu.clear(); P.menu.push_back({L"\xE896", Tr(L"Poner este fondo", L"Set this wallpaper"), [g] { Get(g); }}); P.menu.push_back({L"\xE77B", Tr(L"Más de ", L"More by ") + g.author, [g] { P.field[L"#galeria"] = g.author; P.tag = 0; P.scroll = 0; }}); P.menu.push_back({L"\xE7BA", Tr(L"Avisar de un problema", L"Report a problem"), [g] { ShellExecuteW(P.wnd, L"open", GalleryPage((L"/issues/new?title=" + g.id).c_str()).c_str(), nullptr, nullptr, SW_SHOW); }}); if (P.owner) P.menu.push_back({L"\xE74D", Tr(L"Retirar de la galería", L"Remove from the gallery"), [g] { Withdraw(g); }}); ShowMenu(); };
    float gap = 15; int cols = std::max(1, int((R - l + gap) / (222 + gap))); float cw = (R - l - gap * (cols - 1)) / cols, ch = cw * 9 / 16, step = ch + 70; int n = (int)V.size(); bool house = !P.tag && !(P.sift & ~4); static float tall = 0; P.maxScroll = std::max(0.f, (n + cols - 1) / cols * step + (house ? tall : 0) - (bottom - top) + 8); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); float sc = To(L"desplaza", P.scroll); P.clipTop = top - 6; P.clipBottom = bottom;
    P.rt->PushAxisAlignedClip({l - 10, top - 6, R + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); if (house) { float y = top + (n + cols - 1) / cols * step - sc + slide + (n ? 10 : 0); tall = House(l, R, y) - y + 14; } if (!n && (!house || tall < 20)) Text(P.sift || P.tag ? Tr(L"Nada con esos filtros.", L"Nothing matches those filters.") : Tr(L"Nada con ese nombre.", L"Nothing by that name."), P.body, {l, top + 40, R, top + 64}, C(kDim), CENTER);
    for (int k = 0; k < n; k++) {
        auto g = P.shop[V[k]]; float x = l + (k % cols) * (cw + gap), y = top + (k / cols) * step - sc + slide; if (y > bottom || y + step < top) { if ((y > bottom + 900 || y + step < top - 900) && g.id != P.pick) P.pics.erase(g.id); continue; } D2D1_RECT_F c{x, y, x + cw, y + ch + 57}, img{x + 3, y + 3, x + cw - 3, y + ch}; bool mine = have(g), sel = g.id == P.pick; auto busy = doing(g);
        int i = AddHit(c, [g] { P.pick = P.pick == g.id ? L"" : g.id; }, true, [g, more] { more(g); }); std::wstring act = !busy.empty() ? busy : mine ? Tr(L"Poner", L"Use") : Tr(L"Descargar", L"Download"); float bw = Width(act, P.mid) + 50; D2D1_RECT_F q{(x * 2 + cw - bw) / 2, y + ch / 2 - 18, (x * 2 + cw + bw) / 2, y + ch / 2 + 20}; int go = AddHit(q, [g] { Get(g); }, true);
        float hot = To(L"g" + g.id, P.hot == i || P.hot == go ? 1.f : 0.f), show = busy.empty() ? hot : 1.f; Fill(c, 14, sel ? C(kPicked, .6f) : C(0xFFFFFF, .05f * hot)); Fill(img, 12, C(0xFFFFFF, .05f)); auto p = P.pics.find(g.id); if (p == P.pics.end()) Thumbs(g); else if (p->second) Picture(p->second, img, img, 12); Stroke({img.left + .5f, img.top + .5f, img.right - .5f, img.bottom - .5f}, 12, sel ? C(kGlow) : C(0xFFFFFF, .10f + .22f * hot), sel ? 2.f : 1.f);
        if (show > .02f) { Fill(img, 12, C(kInk, .45f * show)); if (busy.empty()) FillAcc(q, 10, show); else Fill(q, 10, C(0x202A4A, .95f)); if (P.hot == go) Fill(q, 10, C(0xFFFFFF, .12f)); Text(mine ? L"\xE73E" : L"\xE896", P.iconS, {q.left + 12, q.top + 12, q.left + 32, q.bottom}, C(0xFFFFFF, show), CENTER); Text(act, P.mid, {q.left + 38, q.top + 9, q.right, q.bottom}, C(0xFFFFFF, show)); }
        if (P.busy && P.busy->key == g.id && P.progress > 0) { D2D1_RECT_F b{img.left + 12, img.bottom - 14, img.right - 12, img.bottom - 9}; Fill(b, 2.5f, C(0xFFFFFF, .2f)); FillAcc({b.left, b.top, b.left + (b.right - b.left) * P.progress / 100.f, b.bottom}, 2.5f); }
        if (mine && show < .98f) { D2D1_RECT_F d{img.right - 34, img.top + 8, img.right - 8, img.top + 34}; FillAcc(d, 13, 1 - show); Text(L"\xE73E", P.iconS, {d.left, d.top + 6, d.right, d.bottom}, C(0xFFFFFF, 1 - show), CENTER); }
        Text(g.title, P.mid, {x + 8, y + ch + 7, x + cw - 6, y + ch + 28}, C(kText)); Text(facts(g), P.small_, {x + 8, y + ch + 29, x + cw - 6, y + ch + 48}, C(kDim)); FocusRing(i, c, 14);
    }
    P.rt->PopAxisAlignedClip(); if (R == r) return;
    auto g = *pick; bool mine = have(g); auto busy = doing(g); D2D1_RECT_F s{R + 16, top - 3, r, bottom}; Box(s); float x = s.left + 16, w = s.right - s.left - 32, y = s.top + 16; D2D1_RECT_F img{x, y, x + w, y + w * 9 / 16}; Fill(img, 10, C(0xFFFFFF, .05f)); if (auto p = P.pics.find(g.id); p == P.pics.end()) Thumbs(g); else if (p->second) Picture(p->second, img, img, 10); Mini(L"\xE711", L"cierraficha", {img.right - 36, img.top + 6, img.right - 6, img.top + 36}, true, [] { P.pick.clear(); }); y = img.bottom + 14;
    Text(g.title, P.head, {x, y, x + w, y + 26}, C(kText)); Text(Tr(L"De ", L"By ") + g.author, P.body, {x, y + 26, x + w, y + 48}, C(kLabel)); y += 60; auto line = [&](const wchar_t* a, const std::wstring& b) { if (y + 24 > s.bottom - 160) return; Text(a, P.body, {x, y, x + w * .42f, y + 22}, C(kDim)); Text(b, P.body, {x + w * .42f, y, x + w, y + 22}, C(kText), RIGHT); y += 25; };
    line(Tr(L"Tipo", L"Type"), kindName(g)); if (g.kind == L"video") line(Tr(L"Duración", L"Length"), std::to_wstring(g.seconds) + L" s" + (g.soundBytes ? Tr(L", con sonido", L", with sound") : L"")); if (g.kind != L"creado") line(Tr(L"Tamaño", L"Size"), std::to_wstring(g.w) + L" × " + std::to_wstring(g.h)); line(Tr(L"Pesa", L"Weight"), Weight(g.bytes + g.soundBytes)); if (g.used >= 0) line(Tr(L"Descargas", L"Downloads"), std::to_wstring(g.used)); line(Tr(L"Categorías", L"Categories"), TagsOf(g)); line(Tr(L"Publicado", L"Published"), g.date); line(Tr(L"Licencia", L"Licence"), g.license);
    y = s.bottom - 148; Button(mine ? L"\xE73E" : L"\xE896", !busy.empty() ? busy : mine ? Tr(L"Poner de fondo", L"Set as wallpaper") : Tr(L"Descargar y poner", L"Download and set"), {x, y, x + w, y + 42}, busy.empty(), [g] { Get(g); }); y += 50;
    if (!mine) Button(L"\xE8B7", Tr(L"Solo descargar", L"Download only"), {x, y, x + w, y + 38}, false, [g] { Get(g, true); }); else if (g.kind == L"creado") Button(L"\xE70F", Tr(L"Abrir en el editor", L"Open in the editor"), {x, y, x + w, y + 38}, false, [g] { EditWith(CfgIn(L"galeria", g.id)); }); else Button(L"\xE790", Tr(L"Crear a partir de él", L"Create from it"), {x, y, x + w, y + 38}, false, [g] { EditWith(CfgIn(L"galeria", g.id)); }); y += 46; Button(L"\xE712", Tr(L"Más opciones", L"More options"), {x, y, x + w, y + 38}, false, [g, more, x, y] { more(g); P.menuAt = {x, y - 150}; });
}

// ---------- Traer fondos de otros programas ----------
static void LookAround() { P.looked = false; CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); auto r = new std::pair<std::vector<Found>, int>; r->first = FindOthers(r->second); PostMessageW(P.wnd, WMA_NET, NET_FOUND, (LPARAM)r); return 0; }, nullptr, 0, nullptr)); }
static void OpenBring() { P.notice = 0; CfgSet(L"aviso_traer", L"1"); P.page = PAGE_BRING; P.scroll = 0; P.anim[L"desplaza"] = 0; P.anim[L"pagina"] = 0; LookAround(); Repaint(); }
static void BringAll() {
    int n = 0; for (auto& f : P.found) if (f.take && !f.have) { auto j = std::make_shared<Job>(); j->src = f.file; j->title = f.title; j->key = FoundKey(f.file); Import(j); n++; } if (!n) return; P.page = PAGE_HOME; P.show = 0; P.scroll = 0; P.anim[L"pagina"] = 0;
}
static void Bring(float slide) {
    float l = kNav + kPad, r = P.w - kPad, top = kTop + 78, bottom = P.h - 14; int n = (int)P.found.size(), take = 0, mine = 0; std::vector<char> has(n); for (int k = 0; k < n; k++) { has[k] = P.found[k].have; mine += has[k]; take += !has[k] && P.found[k].take; }
    Header(l, Tr(L"Traer fondos", L"Bring wallpapers"), Tr(L"De Wallpaper Engine y Lively. En el mismo disco no ocupan nada más, y allí no se cambia nada", L"From Wallpaper Engine and Lively. On the same drive they take no extra space, and nothing changes there"), r - 420);
    if (!P.looked || !n) { P.maxScroll = 0; float y = (top + bottom) / 2 - 60; Text(P.looked ? L"\xE8B7" : L"\xE895", P.icon, {l, y, r, y + 26}, C(kLabel), CENTER); Text(P.looked ? Tr(L"No hay fondos que traer", L"Nothing to bring in") : Tr(L"Buscando en tu PC…", L"Looking in your PC…"), P.head, {l, y + 36, r, y + 62}, C(kText), CENTER); if (P.looked) Text(P.other ? Tr(L"Los que tienes son páginas web o programas, y esos solo funcionan en el suyo.", L"The ones you have are web pages or programs, which only work in their own app.") : Tr(L"Aquí aparecen los vídeos e imágenes de Wallpaper Engine y Lively, si los tienes instalados.", L"Videos and pictures from Wallpaper Engine and Lively show up here, if installed."), P.body, {l, y + 66, r, y + 90}, C(kDim), CENTER); return; }
    auto go = take == 1 ? std::wstring(Tr(L"Traer 1 fondo", L"Bring 1 wallpaper")) : Tr(L"Traer ", L"Bring ") + std::to_wstring(take) + Tr(L" fondos", L" wallpapers"); float gw = Width(go, P.mid) + 62; if (take) Button(L"\xE896", go, {r - gw, kTop + 12, r, kTop + 50}, true, BringAll); bool all = take == n - mine; if (n > mine) Button(all ? L"\xE739" : L"\xE73A", all ? Tr(L"Ninguno", L"None") : Tr(L"Todos", L"All"), {r - (take ? gw + 8 : 0) - 122, kTop + 12, r - (take ? gw + 8 : 0), kTop + 50}, false, [all] { for (auto& f : P.found) f.take = !all; });
    float gap = 15; int cols = std::max(2, int((r - l + gap) / (206 + gap))); float cw = (r - l - gap * (cols - 1)) / cols, ch = cw * 9 / 16, step = ch + 62, foot = P.other ? 40.f : 0.f; P.maxScroll = std::max(0.f, (n + cols - 1) / cols * step + foot - (bottom - top) + 8); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); float sc = To(L"desplaza", P.scroll); P.clipTop = top - 6; P.clipBottom = bottom;
    P.rt->PushAxisAlignedClip({l - 10, top - 6, r + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
    for (int k = 0; k < n; k++) {
        float x = l + (k % cols) * (cw + gap), y = top + (k / cols) * step - sc + slide; if (y > bottom || y + step < top) { if (y > bottom + 900 || y + step < top - 900) P.pics.erase(L"otro:" + std::to_wstring(k)); continue; } auto& f = P.found[k]; bool got = has[k], on = got || f.take; D2D1_RECT_F c{x, y, x + cw, y + ch + 52}, img{x, y, x + cw, y + ch}; int i = AddHit(c, [k] { if (k < (int)P.found.size()) P.found[k].take = !P.found[k].take; }, true); auto key = L"otro:" + std::to_wstring(k);
        float hot = To(key, P.hot == i ? 1.f : 0.f), sel = To(key + L"s", on ? 1.f : 0.f); Fill(img, 12, C(0xFFFFFF, .05f)); auto p = P.pics.find(key); if (p == P.pics.end()) { Com<ID2D1Bitmap> b; if (TakeLeaf(L"otro:" + f.thumb, f.thumb, b)) { P.pics[key] = b; p = P.pics.find(key); } }
        if (p != P.pics.end() && p->second) Pic(p->second, img, img, 12, .45f + .55f * sel); else Text(L"\xE714", P.iconL, {img.left, (img.top + img.bottom) / 2 - 14, img.right, img.bottom}, C(kLabel), CENTER);
        Stroke({img.left + 1, img.top + 1, img.right - 1, img.bottom - 1}, 11, Mix(0x6A7086, kGlow, got ? 0.f : sel), 1 + sel * (got ? 0.f : 1.f)); if (hot > .01f) Stroke({img.left + .5f, img.top + .5f, img.right - .5f, img.bottom - .5f}, 12, C(0xFFFFFF, .35f * hot), 1);
        D2D1_RECT_F t{img.right - 32, img.top + 8, img.right - 8, img.top + 32}; Fill(t, 12, C(0, .5f)); if (on) { if (got) Fill(t, 12, C(kGreen, .9f)); else FillAcc(t, 12, sel); Text(L"\xE73E", P.iconS, {t.left, t.top + 6, t.right, t.bottom}, C(got ? 0x0B1020 : kOn), CENTER); } else Stroke({t.left + 1, t.top + 1, t.right - 1, t.bottom - 1}, 11, C(0xFFFFFF, .6f), 1.4f);
        Text(f.title, P.mid, {x + 3, y + ch + 7, x + cw, y + ch + 28}, C(kText, .55f + .45f * sel)); Text(got ? std::wstring(Tr(L"Ya lo tienes", L"You have it")) : f.from + (f.scene ? Tr(L", escena: su imagen", L", scene: its picture") : L", " + Weight(f.bytes)), P.small_, {x + 3, y + ch + 28, x + cw, y + ch + 46}, C(kDim)); FocusRing(i, img, 12);
    }
    if (P.other) { float y = top + (n + cols - 1) / cols * step - sc; Text(std::to_wstring(P.other) + Tr(L" más son páginas web o programas: solo funcionan en el suyo.", L" more are web pages or programs: they only work in their own app."), P.body, {l, y + 4, r, y + 28}, C(kDim), CENTER); }
    P.rt->PopAxisAlignedClip();
}

// ---------- Ponerse al día ----------
static void Update() {
    P.notice = 0;
#ifndef PRIVADO
    auto t = new Task; t->name = L"Light Wallpapers " + P.newer; t->step = STEP_DOWNLOAD; auto ok = std::make_shared<bool>(false); auto v = P.newer; t->work = [ok, v](Task* t) { *ok = GetUpdate(v, Report, t, t->stop); };
    t->done = [ok](Task*) { if (*ok) { if (HANDLE h = Launch(L"--actualizado")) { AllowSetForegroundWindow(GetProcessId(h)); CloseHandle(h); return; } } if (SignRefused()) { Say(Tr(L"La versión nueva no lleva una firma buena y no la he instalado. Sigues con la tuya, que funciona igual.", L"The new version has no valid signature, so I did not install it. You keep yours, which works as before.")); return; }      // y no se abre la descarga: sería el mismo archivo
        Say(Tr(L"No se ha podido actualizar desde aquí. Se abre la página para descargarla.", L"It could not update from here. Opening the page to download it.")); Go(L"https://github.com/calviciemaster52/Light-Wallpapers/releases/latest"); }; P.page = PAGE_HOME; Enqueue(t, true);
#else
    Go(L"https://github.com/calviciemaster52/Light-Wallpapers/releases/latest");
#endif
}
// Lo que se ofrece en la portada, de uno en uno y una sola vez cada cosa.
static void NextNotice() {
    if (P.notice || P.creator || P.page == PAGE_SETUP) return; if (CfgGet(L"aviso_inicio", L"").empty()) { if (Autostart()) CfgSet(L"aviso_inicio", L"1"); else { P.notice = 1; Repaint(); return; } }
    if (!CfgGet(L"aviso_traer", L"").empty()) return; static bool asked = false; if (!asked) { asked = true; LookAround(); } else if (P.looked && std::any_of(P.found.begin(), P.found.end(), [](auto& f) { return !f.have; })) { P.notice = 2; Repaint(); }
}
static void Notice(D2D1_RECT_F b, float a) {
    static int kind = 1; if (P.notice) kind = P.notice;      // mientras se va, sigue diciendo lo mismo
    size_t n = P.found.size(); const wchar_t* icon = kind == 1 ? L"\xE7E8" : kind == 2 ? L"\xE896" : L"\xE895"; auto text = kind == 1 ? std::wstring(Tr(L"¿Que tu fondo aparezca solo al encender el PC?", L"Should your wallpaper appear by itself when the PC starts?")) : kind == 2 ? Tr(L"Tienes ", L"You have ") + std::to_wstring(n) + Tr(L" fondos de Wallpaper Engine o Lively. Puedes usarlos aquí.", L" wallpapers from Wallpaper Engine or Lively. You can use them here.") : Tr(L"Hay una versión nueva: la ", L"There is a new version: ") + P.newer + L".";
    Fill(b, 12, C(kAcc, .16f * a)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 12, C(kAcc, .35f * a), 1); Text(icon, P.icon, {b.left + 16, b.top + 17, b.left + 40, b.bottom}, C(kGlow, a), CENTER); auto yes = kind == 1 ? Tr(L"Sí, al encender", L"Yes, at start-up") : kind == 2 ? Tr(L"Verlos", L"Show them") : Tr(L"Actualizar", L"Update"), no = kind == 1 ? Tr(L"No", L"No") : Tr(L"Ahora no", L"Not now"); float w1 = Width(yes, P.mid) + 54, w0 = Width(no, P.mid) + 54, x = b.right - 9; Text(text, P.body, {b.left + 52, b.top + 17, x - w1 - w0 - 24, b.bottom}, C(kText, a)); if (!P.notice || a < .9f) return;
    Button(L"\xE73E", yes, {x - w1, b.top + 9, x, b.bottom - 9}, true, [] { int k = P.notice; P.notice = 0; if (k == 1) { CfgSet(L"aviso_inicio", L"1"); SetAutostart(true); Say(Tr(L"Hecho. Se cambia cuando quieras en Ajustes.", L"Done. Change it any time in Settings.")); } else if (k == 2) OpenBring(); else Update(); }, true);
    Button(L"\xE711", no, {x - w1 - 8 - w0, b.top + 9, x - w1 - 8, b.bottom - 9}, false, [] { int k = std::exchange(P.notice, 0); if (k == 3) CfgSet(L"luego", P.newer); else CfgSet(k == 1 ? L"aviso_inicio" : L"aviso_traer", L"1"); }, true);
}

static void MakeShortcut() {
    Com<IShellLinkW> l; Com<IPersistFile> f; PWSTR d = nullptr; bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(l.put()))) && SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &d))) {
        l->SetPath(ExePath().c_str()); l->SetWorkingDirectory(BaseDir().c_str()); l->SetDescription(APP_NAME);
        ok = SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(f.put()))) && SUCCEEDED(f->Save((std::wstring(d) + L"\\" APP_NAME L".lnk").c_str(), TRUE)); CoTaskMemFree(d);
    }
    Say(ok ? Tr(L"Listo: tienes el acceso directo en el escritorio.", L"Done: the shortcut is on your desktop.") : Tr(L"No se pudo crear el acceso directo.", L"The shortcut could not be created."));
}
static void Restore() {
    if (MessageBoxW(P.wnd, Tr(L"Se pondrá tu fondo de siempre, dejará de abrirse con el PC y el programa se cerrará.\nTus fondos añadidos se conservan.", L"Your usual wallpaper comes back, the app stops starting with the PC and closes.\nThe wallpapers you added are kept."), Tr(L"Volver a mi fondo y salir", L"Restore my wallpaper and quit"), MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    CfgSet(L"pantallas", L"0"); for (auto k : {L"rotar", L"rotar_inicio", L"horario"}) CfgSet(k, L"0"); if (HANDLE h = Apply(L"original")) { WaitForSingleObject(h, 8000); CloseHandle(h); } SetAutostart(false); SetContextMenu(false); if (HWND h = Host()) PostMessageW(h, WM_CLOSE, 0, 0); else DestroyWindow(P.wnd);
}
static void About(float slide) {
    float l = kNav + kPad, r = P.w - kPad, top = kTop + 72; P.maxScroll = std::max(0.f, 662 - P.h); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); float y = kTop + 78 + slide - To(L"desplaza", P.scroll); P.clipTop = top; P.clipBottom = P.h; Header(l, APP_NAME, Tr(L"Versión " APP_VERSION L" · Fondos animados que no se notan", L"Version " APP_VERSION L" · Animated wallpapers you never feel"));
    struct { const wchar_t *icon, *title, *text; UINT color; } info[] = {
        {L"\xE768", Tr(L"Ves el escritorio", L"Desktop in view"), Tr(L"El fondo se anima. Se dibuja en directo o lo descodifica la propia gráfica, para gastar lo mínimo.", L"The wallpaper moves, drawn live or decoded by the graphics card itself, to use the minimum."), kGreen},
        {L"\xE769", Tr(L"Hay ventanas delante", L"Windows in front"), Tr(L"Se detiene por completo, pantalla a pantalla, y sigue al instante cuando vuelves.", L"It stops completely, screen by screen, ready to continue the instant you come back."), kLabel},
        {L"\xE7FC", Tr(L"Juegas o ves una película", L"Gaming or watching a film"), Tr(L"A pantalla completa se cierra solo y devuelve toda su memoria.", L"In full screen it closes itself and gives back all its memory."), 0xFFC27A}};
    P.rt->PushAxisAlignedClip({l - 8, top, r + 8, P.h}, D2D1_ANTIALIAS_MODE_ALIASED); float gap = 14, cw = (r - l - gap * 2) / 3;
    for (int k = 0; k < 3; k++) { D2D1_RECT_F b{l + (cw + gap) * k, y, l + (cw + gap) * k + cw, y + 158}; Fill(b, 14, C(0xFFFFFF, .045f)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 14, C(0xFFFFFF, .07f), 1);
        Text(info[k].icon, P.icon, {b.left + 18, b.top + 18, b.left + 42, b.top + 42}, C(info[k].color), CENTER); Text(info[k].title, P.head, {b.left + 18, b.top + 48, b.right - 12, b.top + 74}, C(kText)); Text(info[k].text, P.wrap, {b.left + 18, b.top + 78, b.right - 16, b.bottom - 8}, C(kDim)); }
    y += 184; Text(Tr(L"Cómo se usa", L"How to use it"), P.head, {l, y, r, y + 26}, C(kText)); y += 34;
    for (auto t : {Tr(L"Haz clic en un fondo para ponerlo. Se guarda solo.", L"Click a wallpaper to use it. It is saved by itself."), Tr(L"Arrastra o pega (Ctrl+V) vídeos, imágenes o carpetas para añadirlos. Tus archivos originales no se tocan.", L"Drop or paste (Ctrl+V) videos, images or folders to add them. Your original files are not touched."), Tr(L"También puedes pegar la dirección de un vídeo, por ejemplo de YouTube.", L"You can also paste the address of a video, for example from YouTube."), Tr(L"«Personalizar» cambia cualquier fondo: voltear, girar, colores, 94 efectos o un reloj encima. El original no se toca.", L"\"Customise\" changes any wallpaper: flip, turn, colours, 94 effects or a clock on top. The original is not touched."), Tr(L"«Crear» abre Light Creator, para hacer los tuyos por capas.", L"\"Create\" opens Light Creator, to make your own with layers."), Tr(L"Puedes cerrar esta ventana: el fondo sigue. Se vuelve a abrir desde el icono junto al reloj.", L"You can close this window: the wallpaper stays. Open it again from the icon next to the clock.")}) {
        P.br->SetColor(C(kAcc)); P.rt->FillEllipse({{l + 5, y + 11}, 3, 3}, P.br); Text(t, P.body, {l + 20, y, r, y + 22}, C(0xCDD3E6)); y += 27; }
    y += 18; float bw = std::min(250.f, (r - l - 3 * gap) / 4);
    Button(L"\xE8B7", Tr(L"Abrir mis fondos", L"Open my wallpapers"), {l, y, l + bw, y + 42}, false, [] { CreateDirectoryW(LibraryDir().c_str(), nullptr); ShellExecuteW(P.wnd, L"open", LibraryDir().c_str(), nullptr, nullptr, SW_SHOW); }, true);
    Button(L"\xE71B", Tr(L"Crear acceso directo", L"Create shortcut"), {l + bw + gap, y, l + 2 * bw + gap, y + 42}, false, MakeShortcut, true);
    Button(L"\xE7A7", Tr(L"Volver a mi fondo y salir", L"Restore mine and quit"), {l + 2 * (bw + gap), y, l + 3 * bw + 2 * gap, y + 42}, false, Restore, true);
    if (Installed()) Button(L"\xE74D", Tr(L"Desinstalar", L"Uninstall"), {l + 3 * (bw + gap), y, l + 4 * bw + 3 * gap, y + 42}, false, [] { if (HANDLE h = Launch(L"--desinstalar")) { AllowSetForegroundWindow(GetProcessId(h)); CloseHandle(h); } }, true); else if (CanInstall()) Button(L"\xE896", Tr(L"Instalar en este PC", L"Install on this PC"), {l + 3 * (bw + gap), y, l + 4 * bw + 3 * gap, y + 42}, false, [] { P.page = PAGE_SETUP; P.anim[L"pagina"] = 0; }, true);
    y += 42 + gap; Button(L"\xE74E", Tr(L"Hacer una copia", L"Make a copy"), {l, y, l + bw, y + 42}, false, Backup, true); Button(L"\xE896", Tr(L"Recuperar una copia", L"Bring back a copy"), {l + bw + gap, y, l + 2 * bw + gap, y + 42}, false, Recover, true);
    Button(L"\xEBE8", Tr(L"Avisar de un fallo", L"Report a problem"), {l + 2 * (bw + gap), y, l + 3 * bw + 2 * gap, y + 42}, false, ReportBug, true); P.rt->PopAxisAlignedClip();
    if (!P.news) LookNews();      // al abrir esta página se mira si hay versión nueva
    if (Newer(P.newer)) Button(L"\xE896", Tr(L"Actualizar a la ", L"Update to ") + P.newer, {r - 220, kTop + 12, r, kTop + 50}, true, Update); else if (P.news == 2) Text(Tr(L"Tienes la última versión", L"You have the latest version"), P.body, {r - 260, kTop + 20, r, kTop + 44}, C(kGreen), RIGHT);
}

static bool Setup(); static void Ready(); static void Dress_(); static void Reveal(); static void Paint(const RECT* part = nullptr); static void Edited(); static LRESULT CALLBACK PanelProc(HWND w, UINT m, WPARAM wp, LPARAM lp);
[[noreturn]] static void Bye() { for (int i = 0; P.working && i < 40; i++) Sleep(50); TerminateProcess(GetCurrentProcess(), 0); for (;;) {} }      // la gráfica tiene su propio hilo: se sale de golpe, con todo ya guardado
#include "codigo.h"
#include "creador.h"
static int Ideas() { return (int)std::size(kIdeas); } static std::wstring IdeaName(int k) { return Tr(kIdeas[k].es, kIdeas[k].en); } static std::shared_ptr<const Creation> IdeaDoc(int k) { return Doc(IdeaText(k)); }
static void PutIdea(int k) {      // se guarda como una creación más; si ya estaba, se pone la que hay, con los cambios que tenga
    std::wstring n; for (auto c : IdeaName(k)) if (!wcschr(L"<>:\"/\\|?*", c)) n += c; auto id = L"creado:" + n; if (!Exists(CreationPath(n))) {
        auto c = IdeaDoc(k); CreateDirectoryW(LibraryDir().c_str(), nullptr); if (!c || !SaveCreation(CreationPath(n), *c)) { Say(Tr(L"No se pudo guardar: mira si queda sitio en el disco.", L"It could not be saved: check the free space on the disk.")); return; }
        CloseHandle(CreateThread(nullptr, 0, [](void* h) -> DWORD { if (h) { WaitForSingleObject(h, 20000); CloseHandle(h); } if (P.wnd) PostMessageW(P.wnd, WMA_LIBRARY, 0, 0); return 0; }, Launch(L"--captura \"" + id + L"\" \"" + PosterPath(id, 0, 0) + L"\" -1 640 360 0"), 0, nullptr));
    }
    Refresh(); Use(id); Say(Tr(L"Puesto. Lo tienes también en Inicio.", L"Done. It is in Home too."));
}

static void Edited() {      // un cuadro de texto ha cambiado mientras se escribe
    if (P.edit == L"#hex") { if (P.text.size() == 6) { wchar_t* e; UINT v = wcstoul(P.text.c_str(), &e, 16); if (!*e) { ToHsv(v, K_.h, K_.s, K_.v); if (K_.set) K_.set(v); } } }
    else if (P.edit == L"#encima" && Z.over > 0 && Z.over < (int)Z.c.layers.size() && Z.c.layers[Z.over].text != P.text) { Before(L"texto"); Z.c.layers[Z.over].text = P.text; Shown(); } EditedStudio();
}
static D2D1_RECT_F FrameButton(int k) { float x = P.w - 52 - 46 * float(k); return {x, 7, x + 42, 39}; }     // 0 cerrar, 1 maximizar, 2 minimizar
static void Toast(ULONGLONG now) {
    float show = To(L"aviso", !P.message.empty() && now - P.messageAt < 6000 ? 1.f : 0.f); if (show < .01f) return; bool two = Width(P.message, P.mid) + 48 > P.w - 200; float w = two ? P.w - 200 : Width(P.message, P.mid) + 48, cx = ((P.creator ? 0 : kNav) + P.w) / 2, y = P.h - 26 - 46 * show - (!P.creator && P.page == PAGE_HOME && !P.chosen.empty() ? 76 : 0); D2D1_RECT_F b{cx - w / 2, y, cx + w / 2, y + 44}; for (int g = 6; g > 0; g--) Stroke({b.left - g, b.top - g + 3, b.right + g, b.bottom + g + 3}, 22.f + g, Raw(0, .06f * show), 2); Fill(b, 22, C(0xF4F5F9, show)); if (two) { Text(P.message, P.wrap, {b.left + 20, b.top + 5, b.right - 20, b.bottom}, C(0x12141C, show), CENTER); return; } Text(P.message, P.mid, {b.left + 14, b.top + 12, b.right - 14, b.bottom}, C(0x12141C, show), CENTER);
}
static void Frame_() { const wchar_t* glyph[] = {L"\xE8BB", IsZoomed(P.wnd) ? L"\xE923" : L"\xE922", L"\xE921"}; for (int k = 0; k < 3; k++) { auto b = FrameButton(k); float hot = To(L"marco" + std::to_wstring(k), P.frameHot == k + 1 ? 1.f : 0.f); Fill(b, 8, k ? C(0xFFFFFF, .14f * hot) : C(0xE0473F, hot)); Text(glyph[k], P.iconS, {b.left, b.top + 9, b.right, b.bottom}, C(0xFFFFFF, .9f), CENTER); } }
// ---------- Recién descargado ----------
// El mismo programa es su instalador: tres interruptores y un botón.
static struct { bool start = true, menu = true, icon = true, busy = false, had = false; std::atomic<int> end{0}; } I_;
static void Portable() {
    CfgSet(L"sin_instalar", L"1"); if (!Host()) { if (CfgGet(L"actual", L"").empty()) RememberOriginal(); if (HANDLE h = Launch(L"--silencio")) CloseHandle(h); } P.page = PAGE_HOME; P.anim[L"pagina"] = 0; if (P.current.empty()) Use(L"escena:ondas"); Repaint();
}
static void Install_() {
    if (I_.busy) return; I_.busy = true; I_.end = 0; Repaint();
    std::thread([] { I_.end = Install(I_.icon, I_.start, I_.menu) ? 1 : 2; }).detach();
    SetTimer(P.wnd, 77, 60, [](HWND w, UINT, UINT_PTR id, DWORD) {
        Repaint(); int end = I_.end; if (!end) return; KillTimer(w, id); I_.busy = false; if (end == 2) { Say(Tr(L"No se ha podido instalar. Puedes usarlo sin instalar o probar otra vez.", L"It could not be installed. Use it without installing or try again.")); return; }
        auto exe = InstallDir() + L"LightWallpapers.exe"; auto cmd = L"\"" + exe + L"\" --actualizado"; STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{}; if (CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, InstallDir().c_str(), &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } DestroyWindow(w); });
}
static void Welcome(float slide) {
    P.maxScroll = P.scroll = 0; static auto show = Doc(IdeaText(12)); auto& q = Play(L"bienvenida"); D2D1_RECT_F h{0, 0, P.w, P.h}; q.box = h; q.drawn = true; float z = std::min(1.f, 1600 / (P.w * P.dpi)); static std::shared_ptr<const Creation> sent; if (sent != show) { sent = show; StageDoc(q.s, show); } StageSize(q.s, UINT(P.w * P.dpi * z), UINT(P.h * P.dpi * z)); StageTime(q.s, -1, true, 1); StageMouse(q.s, P.at.x / P.w, P.at.y / P.h, true); if (auto b = See(q)) Live(q, b, h, h, 0);
    Ramp(h, {0, 0}, {P.w * .8f, 0}, C(kInk, .96f), C(kInk, 0)); Ramp({0, P.h - 160, P.w, P.h}, {0, P.h - 160}, {0, P.h}, C(kInk, 0), C(kInk, .7f));
    float l = std::max(kPad + 8, P.w * .07f), r = l + 450, y = std::max(70.f, P.h / 2 - 264) + slide; Logo(l + 24, y + 24, 50, false); y += 64;
    Text(L"Light Wallpapers", P.huge, {l - 3, y, P.w, y + 84}, C(0xFFFFFF)); y += 88; Text(Tr(L"Fondos animados que no se notan. Se detienen solos cuando juegas o tienes ventanas delante.", L"Animated wallpapers you never feel. They stop by themselves when you play or have windows in front."), P.wrap, {l, y, r, y + 46}, C(0xFFFFFF, .82f)); y += 60;
    struct { const wchar_t *icon, *text; bool* on; } rows[] = {{L"\xE7E8", Tr(L"Ponerlo solo al encender el PC", L"Start by itself with the PC"), &I_.start}, {L"\xE8B0", Tr(L"Clic derecho en un vídeo: ponerlo de fondo", L"Right-click a video: set as wallpaper"), &I_.menu}, {L"\xE71B", Tr(L"Icono en el escritorio", L"Icon on the desktop"), &I_.icon}};
    Fill({l, y, r, y + 156}, 14, C(kInk, .62f)); Stroke({l + .5f, y + .5f, r - .5f, y + 155.5f}, 14, C(0xFFFFFF, .09f), 1);
    for (int k = 0; k < 3; k++) { D2D1_RECT_F b{l, y + 52 * k, r, y + 52 * k + 52}; auto on = rows[k].on; int i = AddHit(b, [on] { if (!I_.busy) *on = !*on; }); if (P.hot == i) Fill({b.left + 5, b.top + 5, b.right - 5, b.bottom - 5}, 9, C(0xFFFFFF, .05f)); Text(rows[k].icon, P.icon, {l + 16, b.top + 15, l + 42, b.bottom}, C(kLabel), CENTER); Text(rows[k].text, P.body, {l + 54, b.top + 16, r - 70, b.bottom}, C(kText)); Toggle(L"ins" + std::to_wstring(k), *on, r - 18, b.top + 26); FocusRing(i, b, 12); }
    y += 174; Button(I_.busy ? L"\xE895" : L"\xE896", I_.busy ? Tr(L"Instalando…", L"Installing…") : I_.had ? Tr(L"Actualizar a la " APP_VERSION, L"Update to " APP_VERSION) : Tr(L"Instalar", L"Install"), {l, y, l + 220, y + 50}, true, Install_); if (!I_.busy) Button(L"\xE768", Tr(L"Usar sin instalar", L"Use without installing"), {l + 232, y, r, y + 50}, false, Portable);
    y += 64; Text(Tr(L"Solo para tu usuario y sin permisos de administrador. Se quita cuando quieras desde Ajustes de Windows.", L"For your user only, with no administrator rights. Remove it any time from Windows Settings."), P.wrap, {l, y, r, y + 44}, C(0xFFFFFF, .6f));
}
#include "guia.h"
#include "buscador.h"
static void Rail() {      // navegación: un foco cae desde el borde sobre la página en la que estás
    static const struct { const wchar_t *es, *en; } nav[] = {{L"Inicio", L"Home"}, {L"Crear", L"Create"}, {L"Galería", L"Gallery"}, {L"Personalizar", L"Customise"}, {L"Pantallas", L"Screens"}, {L"Ajustes", L"Settings"}, {L"Acerca de", L"About"}}; float xs[7], ws[7], x = kPad + 50; for (int k = 0; k < 7; k++) { xs[k] = x; ws[k] = Width(Tr(nav[k].es, nav[k].en), P.mid); x += ws[k] + 32; }
    float sel = To(L"seccion", float(P.page > PAGE_ABOUT ? PAGE_HOME : P.page)); int a = std::clamp(int(sel), 0, 6), b0 = std::min(a + 1, 6); float f = sel - a, sx = xs[a] + (xs[b0] - xs[a]) * f, sw = ws[a] + (ws[b0] - ws[a]) * f; Halo({sx + sw / 2, -4}, 34 + sw * .9f, 62, kAcc, .60f); FillAcc({sx, 0, sx + sw, 3}, 1.5f); Logo(kPad + 14, 30, 30, false);
    for (int k = 0; k < 7; k++) { D2D1_RECT_F b{xs[k] - 15, 8, xs[k] + ws[k] + 15, 50}; int i = AddHit(b, [k] { if (P.page == k) { P.scroll = 0; return; } EndEdit(true); Keep_(); P.share.clear(); P.chosen.clear(); P.page = k; P.scroll = 0; P.anim[L"desplaza"] = 0; P.anim[L"pagina"] = 0; }); float hot = To(L"nav" + std::to_wstring(k), P.hot == i ? 1.f : 0.f), on = std::max(0.f, 1 - std::abs(sel - k)); Fill({b.left, 12, b.right, 48}, 10, C(0xFFFFFF, .07f * hot * (1 - on))); Text(Tr(nav[k].es, nav[k].en), P.mid, {b.left, 20, b.right, 46}, Mix(0xBDC2D1, 0xFFFFFF, std::max(on, hot)), CENTER); FocusRing(i, b, 10); }
    SeekDoor(xs[6] + ws[6] + 24);
}
static int StudioBeat();
static void Compose() {      // toda la ventana, de atrás adelante
    CodeDrawn(true); Ringed = false; P.told.clear(); P.hits.clear(); P.rt->SetTransform(D2D1::Matrix3x2F::Identity()); auto sz = P.rt->GetSize(); P.w = sz.width; P.h = sz.height; P.rt->Clear(C(kInk));
    int hot0 = P.hot, focus0 = P.focus; bool veil = !P.menu.empty() || K_.on || Bk.on; if (veil) P.hot = P.focus = -1;      // con el menú abierto, lo de detrás no reacciona
    if (P.creator) Studio();
    else {
        Mist(); float in = To(L"pagina", 1), slide = (1 - in) * 22; int page = P.page; static int last = PAGE_HOME, way = 1; if (page != last) { way = page > last ? 1 : -1; last = page; } bool glide = in < .99f && P.motion && !Lively() && page < PAGE_STUDIO; if (glide) P.rt->SetTransform(D2D1::Matrix3x2F::Translation((1 - in) * 54 * way, 0));      // entra por el lado al que se va
        if (page == PAGE_HOME) Home(slide); else if (page == PAGE_CREATE) Create(slide); else if (page == PAGE_GALLERY) Gallery(slide); else if (page == PAGE_EFFECTS) Personal(slide); else if (page == PAGE_SCREENS) ScreensPage(slide); else if (page == PAGE_SETTINGS) Settings(slide); else if (page == PAGE_BRING) Bring(slide); else if (page == PAGE_SETUP) Welcome(slide); else About(slide);
        if (glide) P.rt->SetTransform(D2D1::Matrix3x2F::Identity()); if (in < .99f) Fill({kNav, 0, P.w, P.h}, 0, C(kInk, (1 - in) * .85f)); if (page != PAGE_SETUP) { Dusk dusk(page == PAGE_HOME && HeroEnd > kTop + 30); Rail(); }
    }
    Ripple(); if (float v = To(L"telon", 1.f); v < .99f) Fill({0, 0, P.w, P.h}, 0, C(kInk, (1 - v) * .75f)); if (!P.creator || E.phase >= 9) { Dusk dusk(P.page == PAGE_HOME && HeroEnd > kTop + 30); Frame_(); } Toast(GetTickCount64()); if (!P.creator) Drawer(); P.hot = hot0; P.focus = focus0; if (Bk.on) DrawSeek(); else if (!veil && !P.drawer) DrawGuide(); if (K_.on) DrawPick(); if (!P.menu.empty()) DrawMenu(); else if (!K_.on && !Bk.on) DrawTip(); if (P.keys && !Ringed && P.focus >= 0 && P.focus < (int)P.hits.size()) if (auto& q = P.hits[P.focus]; q.r.right - q.r.left < P.w * .9f && (!q.scrolls || (q.r.bottom > P.clipTop && q.r.top < P.clipBottom))) FocusRing(P.focus, q.r, 8); CodeDrawn(false); if (!P.ghost) Speak();
}
static void Doze(bool on);
static void Send(const std::vector<RECT>& dirty, HRESULT hr) {
    if (SUCCEEDED(hr) && P.rough) {
        P.gpu->CopyResource(P.copy, P.paper); D3D11_MAPPED_SUBRESOURCE m; D3D11_TEXTURE2D_DESC t; P.copy->GetDesc(&t); if (FAILED(P.gpu->Map(P.copy, 0, D3D11_MAP_READ, 0, &m))) return;
        BITMAPINFO b{{sizeof(BITMAPINFOHEADER), LONG(m.RowPitch / 4), -LONG(t.Height), 1, 32, BI_RGB}}; HDC dc = GetDC(P.wnd); SetDIBitsToDevice(dc, 0, 0, t.Width, t.Height, 0, 0, 0, t.Height, m.pData, &b, DIB_RGB_COLORS); ReleaseDC(P.wnd, dc); P.gpu->Unmap(P.copy, 0); return;
    }
    if (SUCCEEDED(hr)) { DXGI_PRESENT_PARAMETERS pp{}; pp.DirtyRectsCount = (UINT)dirty.size(); pp.pDirtyRects = dirty.empty() ? nullptr : const_cast<RECT*>(dirty.data()); P.mt->Enter(); hr = P.swap->Present1(0, 0, &pp); P.mt->Leave(); P.covered = hr == DXGI_STATUS_OCCLUDED; }
    if (hr == D2DERR_RECREATE_TARGET || hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) { DropTarget(); Repaint(); }
}
static int HitAt(float x, float y);
static void Under() {      // al cambiar de página o desplazarse, lo de debajo del ratón es otra cosa aunque no se haya movido
    static int page = -1; static float at = 0; float sc = P.anim[L"desplaza"]; if (page == P.page && at == sc) return; page = P.page; at = sc;
    if (P.keys || P.drag || P.pad || !P.menu.empty() || K_.on) return; if (int i = HitAt(P.at.x, P.at.y); i != P.hot) { P.hot = i; P.moving = true; }
}
static void Paint(const RECT*) {
    if (IsIconic(P.wnd)) return; bool had = P.rt; ULONGLONG t0 = GetTickCount64(); if (!Target()) return; if (!had && Tracing()) Log(L"gráfica de la ventana lista en %d ms", int(GetTickCount64() - t0)); static int page = -1; if (page != P.page) { page = P.page; DropSamples(); } StageListen(!P.creator && P.page == PAGE_EFFECTS && Z.tab == 4); ULONGLONG now = GetTickCount64(); P.pace = 1 - std::exp(-float(std::min<ULONGLONG>(now - P.tick, 50)) / 60); P.tick = P.painted = now; P.moving = false; P.layered = false;
    if (Lit.at < 1) { Lit.at += float(P.pace) * .22f; UINT a = Blend(Lit.a, Lit.toA, P.pace * .5f), b = Blend(Lit.b, Lit.toB, P.pace * .5f); if (Lit.at >= 1) { a = Lit.toA; b = Lit.toB; } else P.moving = true; Dye(a, b); Shades(); } else if (!had) { Dye(Lit.toA, Lit.toB); Shades(); if (Pale) Edge_(); }
    for (auto& [k, q] : P.live) { q.drawn = q.solid = false; q.box = {}; } P.beats.clear(); P.slow = false; LARGE_INTEGER q0, q1, q2, q3, qf; QueryPerformanceFrequency(&qf); QueryPerformanceCounter(&q0); P.rt->BeginDraw(); Compose(); QueryPerformanceCounter(&q1); Under(); HRESULT hr = P.rt->EndDraw(); QueryPerformanceCounter(&q2); Send({}, hr); QueryPerformanceCounter(&q3); P.cost[0] += (q1.QuadPart - q0.QuadPart) * 1e3 / qf.QuadPart; P.cost[1] += (q2.QuadPart - q1.QuadPart) * 1e3 / qf.QuadPart; P.cost[2] += (q3.QuadPart - q2.QuadPart) * 1e3 / qf.QuadPart; P.cost[3]++; if (Tracing() && !had) Log(L"  componer %.0f, pintar %.0f, enviar %.0f ms", (q1.QuadPart - q0.QuadPart) * 1e3 / qf.QuadPart, (q2.QuadPart - q1.QuadPart) * 1e3 / qf.QuadPart, (q3.QuadPart - q2.QuadPart) * 1e3 / qf.QuadPart); Curtain(); Samples(); for (auto& [k, q] : P.live) if (!q.drawn && k != L"muestra") { q.bmp.reset(); q.gen = -1; }
    P.still = !P.moving; for (auto& [k, q] : P.live) if (q.drawn && !q.solid) P.still = false;
    if (P.moving && !P.covered) SetTimer(P.wnd, 2, 12, nullptr); else KillTimer(P.wnd, 2);
}
// Ha llegado una imagen nueva. Si lo demás está quieto, la interfaz ya pintada se guarda una vez y luego basta poner la imagen y esa capa encima.
static void Frame() {
    // Windows deja para el final los repintados y los relojes. Con una gráfica lenta siempre hay otra imagen esperando y no les tocaría nunca: la ventana parecería colgada.
    if (MSG m; PeekMessageW(&m, P.wnd, WM_TIMER, WM_TIMER, PM_REMOVE)) { DispatchMessageW(&m); if (!IsWindow(P.wnd)) return; } if (GetUpdateRect(P.wnd, nullptr, FALSE)) { StageHeed(); UpdateWindow(P.wnd); return; }
    StageHeed(); if (P.moving || P.asleep || !P.rt || IsIconic(P.wnd)) return; Samples(); if (!P.still || (P.slow && GetTickCount64() - P.painted > 110)) { Repaint(); return; }
    if (P.beats.empty() && std::none_of(P.live.begin(), P.live.end(), [](auto& q) { return q.second.solid; })) return;
    if (!P.layered) {
        Com<ID2D1Image> back; P.rt->GetTarget(back.put()); auto px = P.rt->GetPixelSize(); if (!P.layer || P.layer->GetPixelSize().width != px.width || P.layer->GetPixelSize().height != px.height) P.rt->CreateBitmap(px, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96 * P.dpi, 96 * P.dpi), P.layer.put()); if (!P.layer) { Repaint(); return; }
        P.rt->SetTarget(P.layer); P.ghost = true; float pace = P.pace; P.pace = 0; P.rt->BeginDraw(); Compose(); HRESULT hr = P.rt->EndDraw(); P.ghost = false; P.pace = pace; P.moving = false; P.rt->SetTarget(back); if (FAILED(hr)) { DropTarget(); Repaint(); return; } P.layered = true;
    }
    if (P.creator) StudioBeat(); std::vector<RECT> dirty; auto px = P.rt->GetPixelSize(); auto grow = [&](D2D1_RECT_F& r) { RECT b{std::max(0L, LONG(std::floor(r.left * P.dpi))), std::max(0L, LONG(std::floor(r.top * P.dpi))), std::min(LONG(px.width), LONG(std::ceil(r.right * P.dpi))), std::min(LONG(px.height), LONG(std::ceil(r.bottom * P.dpi)))}; if (b.right <= b.left || b.bottom <= b.top) return false; r = {b.left / P.dpi, b.top / P.dpi, b.right / P.dpi, b.bottom / P.dpi}; dirty.push_back(b); return true; };
    P.rt->BeginDraw(); P.rt->SetTransform(D2D1::Matrix3x2F::Identity()); std::vector<D2D1_RECT_F> done;
    for (auto& [k, q] : P.live) if (q.solid) { auto r = q.clip; if (!grow(r)) continue; if (auto h = q.all.right - q.all.left; h > 1) StageMouse(q.s, (P.at.x - q.all.left) / h, (P.at.y - q.all.top) / (q.all.bottom - q.all.top), P.at.x > q.clip.left && P.at.x < q.clip.right && P.at.y > q.clip.top && P.at.y < q.clip.bottom); P.rt->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED); Pic(See(q), q.all, q.clip, q.rad, 1, q.grow); P.rt->DrawBitmap(P.layer, &r, 1, D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &r); P.rt->PopAxisAlignedClip(); done.push_back(r); }
    for (auto& b : P.beats) { auto r = b.r; bool in = std::any_of(done.begin(), done.end(), [&](auto& d) { return r.left >= d.left && r.right <= d.right && r.top >= d.top && r.bottom <= d.bottom; }); if (!in && !grow(r)) continue; P.rt->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED); if (!in) P.rt->DrawBitmap(P.layer, &r, 1, D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &r); b.draw(); P.rt->PopAxisAlignedClip(); }
    HRESULT hr = P.rt->EndDraw(); if (!dirty.empty()) Send(dirty, hr);
}
// Sin nadie delante (tapada, minimizada, detrás de otra ventana o un rato sin tocarla) la ventana se queda con su última imagen y no gasta.
static void Doze(bool on) {
    if (on == P.asleep) return; P.asleep = on; StageQuiet(on); if (!P.creator) SetTimer(P.wnd, 1, on ? 3000 : 700, nullptr); if (!on) { P.touched = GetTickCount64(); Repaint(); return; }
    KillTimer(P.wnd, 2); P.layer.reset(); P.layered = false; Said.clear(); if (P.d2dev) P.d2dev->ClearResources(0); if (Tracing()) Log(L"la ventana descansa");
}
static void Stir() { P.touched = GetTickCount64(); if (P.asleep && !IsIconic(P.wnd)) Doze(false); }

static int HitAt(float x, float y) {
    for (int i = (int)P.hits.size() - 1; i >= 0; i--) {
        auto& r = P.hits[i].r;
        if (P.hits[i].scrolls && (y < P.clipTop || y > P.clipBottom)) continue;
        if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) return i;
    }
    return -1;
}
static void Activate(int i) { if (i >= 0 && i < (int)P.hits.size()) { Guided(P.hits[i].r); auto f = P.hits[i].act; f(); Known.clear(); Repaint(); } }

static int FrameHit(LRESULT ht) { return ht == HTCLOSE ? 1 : ht == HTMAXBUTTON ? 2 : ht == HTMINBUTTON ? 3 : 0; }
static LRESULT CALLBACK PanelProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    float x = GET_X_LPARAM(lp) / P.dpi, y = GET_Y_LPARAM(lp) / P.dpi;
    if (m == WM_MOUSEMOVE ? x != P.at.x || y != P.at.y : (m > WM_MOUSEMOVE && m <= WM_MOUSELAST) || (m >= WM_KEYFIRST && m <= WM_KEYLAST) || m == WM_DROPFILES || m == WM_COPYDATA || m == WMA_NET || m == WMA_IMPORT) Stir();
    switch (m) {
    case WM_NCCALCSIZE:      // la ventana dibuja su propio marco; Windows sigue poniendo sombra, esquinas y acople
        if (!wp) break;
        if (IsZoomed(w)) { auto r = &((NCCALCSIZE_PARAMS*)lp)->rgrc[0]; UINT d = UINT(P.dpi * 96); int b = GetSystemMetricsForDpi(SM_CXSIZEFRAME, d) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, d); r->left += b; r->right -= b; r->top += b; r->bottom -= b; if (TaskbarAutoHide()) r->bottom -= 2; }
        return 0;
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; ScreenToClient(w, &p); RECT r; GetClientRect(w, &r); int b = int(6 * P.dpi);
        for (int k = 0; k < 3; k++) { auto f = FrameButton(k); if (p.x >= f.left * P.dpi && p.x < f.right * P.dpi && p.y >= b && p.y < f.bottom * P.dpi) return k == 0 ? HTCLOSE : k == 1 ? HTMAXBUTTON : HTMINBUTTON; }
        if (!IsZoomed(w)) { bool L = p.x < b, R = p.x >= r.right - b, T = p.y < b, B = p.y >= r.bottom - b;
            if (T) return L ? HTTOPLEFT : R ? HTTOPRIGHT : HTTOP; if (B) return L ? HTBOTTOMLEFT : R ? HTBOTTOMRIGHT : HTBOTTOM; if (L) return HTLEFT; if (R) return HTRIGHT; }
        { float hx = p.x / P.dpi, hy = p.y / P.dpi; if (hy >= (P.creator ? kBar : 56.f)) return HTCLIENT; return HitAt(hx, hy) >= 0 ? HTCLIENT : HTCAPTION; } }
    case WM_NCMOUSEMOVE: { int k = FrameHit(wp); if (k != P.frameHot || P.hot >= 0) { P.frameHot = k; P.hot = -1; Repaint(); } TRACKMOUSEEVENT t{sizeof t, TME_LEAVE | TME_NONCLIENT, w}; TrackMouseEvent(&t); if (k) return 0; break; }
    case WM_NCMOUSELEAVE: if (P.frameHot) { P.frameHot = 0; Repaint(); } break;
    case WM_NCLBUTTONDOWN: if (FrameHit(wp)) return 0; break;
    case WM_NCLBUTTONUP: switch (FrameHit(wp)) { case 1: PostMessageW(w, WM_CLOSE, 0, 0); return 0; case 2: ShowWindow(w, IsZoomed(w) ? SW_RESTORE : SW_MAXIMIZE); return 0; case 3: ShowWindow(w, SW_MINIMIZE); return 0; } break;
    case WM_NCACTIVATE: return DefWindowProcW(w, m, wp, -1);
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(w, &ps);  LARGE_INTEGER a, b, f; QueryPerformanceCounter(&a); RECT all; GetClientRect(w, &all); Paint(EqualRect(&all, &ps.rcPaint) ? nullptr : &ps.rcPaint); QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); double ms = (b.QuadPart - a.QuadPart) * 1000. / f.QuadPart; P.paints++; P.spent += ms; P.worst = std::max(P.worst, ms); EndPaint(w, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_GETOBJECT: if (LONG(lp) == -25) return Listen_(wp, lp); break;      // un lector de pantalla quiere saber qué hay
    case kInvoke: Stir(); if (size_t(lp) == Ac.mark) Activate(int(wp)); return 0;      // también despierta a la ventana: quien usa un lector no mueve el ratón
    case WM_SIZE: if (wp == SIZE_MINIMIZED) { Doze(true); return 0; } if (P.rough) DropTarget(); if (P.rt && LOWORD(lp) && HIWORD(lp)) { P.rt->SetTarget(nullptr); P.layer.reset(); P.layered = false; P.mt->Enter(); P.gpu->ClearState(); P.gpu->Flush(); bool ok = SUCCEEDED(P.swap->ResizeBuffers(0, LOWORD(lp), HIWORD(lp), DXGI_FORMAT_UNKNOWN, 0)); P.mt->Leave(); if (!ok || !Canvas()) DropTarget(); } if (P.asleep) Doze(false); Repaint(); return 0;
    case WM_ENTERSIZEMOVE: P.sizing = true; return 0;
    case WM_EXITSIZEMOVE: P.sizing = false; Repaint(); return 0;
    case WM_ACTIVATE: P.active = LOWORD(wp) != WA_INACTIVE; if (P.active) Stir(); else if (!Trial() && P.touched) P.touched = 1; break;      // al irse a otra ventana, descansa en cuanto acaba lo que estuviera moviéndose
    case WMA_FRAME: Frame(); return 0;
    case WMA_LEAF: InterlockedExchange(&Mi.told, 0); Repaint(); return 0;
    case WMA_GPU: if (P.rough) { DropTarget(); Repaint(); } return 0;
    case WMA_LIBRARY: Stir(); Refresh(); Tc.clear(); Repaint(); return 0;
    case WM_GETMINMAXINFO: { if (P.creator && E.phase < 9) { ((MINMAXINFO*)lp)->ptMinTrackSize = {200, 120}; return 0; } RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0); auto i = (MINMAXINFO*)lp; i->ptMinTrackSize = {std::min(LONG(1000 * P.dpi), wa.right - wa.left), std::min(LONG(640 * P.dpi), wa.bottom - wa.top)}; return 0; }
    case WM_DPICHANGED: {
        P.dpi = LOWORD(wp) / 96.f; DropTarget(); auto r = (RECT*)lp;
        SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_MOUSEMOVE: {
        if (!P.tracking) { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, w}; TrackMouseEvent(&t); P.tracking = true; }
        if (P.pad) { auto f = P.pad; f(1, x, y); Repaint(); return 0; }
        if (P.drag) { auto f = P.drag; f(std::clamp((x - P.dragBox.left - 8) / (P.dragBox.right - P.dragBox.left - 16), 0.f, 1.f)); Repaint(); return 0; }
        P.at = {x, y}; int i = HitAt(x, y); if (i != P.hot || P.keys || P.frameHot) { P.hot = i; P.keys = false; P.frameHot = 0; Repaint(); }
        SetCursor(LoadCursorW(nullptr, i < 0 ? IDC_ARROW : Cx.seen && !memcmp(&P.hits[i].r, &Cx.r, sizeof Cx.r) ? IDC_IBEAM : IDC_HAND)); return 0; }
    case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT) return TRUE; break;
    case WM_MOUSELEAVE: P.tracking = false; P.hot = -1; P.at = {-1, -1}; Repaint(); return 0;
    case WM_LBUTTONDOWN: { CodeFlush(); if (CodeActive() && !(x >= Cx.r.left && x <= Cx.r.right && y >= Cx.r.top && y <= Cx.r.bottom)) CodeBlur(); P.press = true; P.down = {x, y}; SetCapture(w); Repaint(); int i = HitAt(x, y); if (i >= 0) Splash(P.hits[i], x, y); if (i >= 0 && P.hits[i].pad && P.menu.empty()) { EndEdit(true); auto f = P.hits[i].pad; P.pad = f; f(0, x, y); Repaint(); return 0; } if (i >= 0 && P.hits[i].drag) { EndEdit(true); Mark(nullptr); P.drag = P.hits[i].drag; P.dragBox = P.hits[i].r; PanelProc(w, WM_MOUSEMOVE, wp, lp); } return 0; }
    case WM_CAPTURECHANGED: if ((HWND)lp == w) return 0; P.drag = nullptr; P.pad = nullptr; if (std::exchange(P.press, false)) Repaint(); return 0;
    case WM_LBUTTONUP: { bool had = std::exchange(P.press, false); Repaint(); if (P.pad) { auto f = P.pad; P.pad = nullptr; ReleaseCapture(); f(2, x, y); Repaint(); return 0; } if (P.drag) { P.drag = nullptr; ReleaseCapture(); return 0; } if (!had) return 0; ReleaseCapture(); P.mouse = {x, y}; int i = HitAt(x, y); if (i >= 0) { auto& q = P.hits[i].r; if (P.down.x < q.left || P.down.x >= q.right || P.down.y < q.top || P.down.y >= q.bottom) return 0; /* soltar en otro sitio es arrepentirse */ } auto was = P.edit; P.inBox = false; Activate(i); if (!was.empty() && P.edit == was && !P.inBox) EndEdit(true); return 0; }
    case WM_CHAR: if (P.edit.empty()) CodeChar(wchar_t(wp)); else if (wp >= 32) Insert(std::wstring(1, wchar_t(wp))); return 0;
    case WM_KILLFOCUS: EndEdit(true); break;
    case WM_COPYDATA: { auto c = (COPYDATASTRUCT*)lp; if (P.creator && c->dwData == 2 && c->cbData >= 4) { std::wstring s((wchar_t*)c->lpData, c->cbData / 2 - 1); if (E.phase < 9) E.arg = s; else if (MayLose()) { if (s == L"nuevo") StartSheet(); else Start(s); } Repaint(); return TRUE; } if (c->dwData != 1 || c->cbData < 4) return 0; std::wstring s((wchar_t*)c->lpData, c->cbData / 2 - 1); if (IsIconic(w)) ShowWindow(w, SW_RESTORE); P.page = PAGE_HOME; Outside = true; Add(s); Outside = false; Repaint(); return TRUE; }
    case WM_DISPLAYCHANGE: { size_t had = P.mons.size(); Detect(); Sync(); if (P.mons.size() > had) Say(Tr(L"Pantalla nueva detectada: ya tiene fondo. Ajústala en «Pantallas».", L"New screen detected and ready. Adjust it in Screens.")); Repaint(); return 0; }
    case WM_RBUTTONUP: { P.mouse = {x, y}; P.keys = false; if (!P.menu.empty()) { P.menu.clear(); Repaint(); return 0; } int i = HitAt(x, y); if (i >= 0 && P.hits[i].alt) { auto f = P.hits[i].alt; f(); } return 0; }
    case WM_MOUSEWHEEL: { POINT q{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; ScreenToClient(w, &q); float qx = q.x / P.dpi, qy = q.y / P.dpi; int by = GET_WHEEL_DELTA_WPARAM(wp); if (K_.on || SeekWheel(by)) return 0; if (P.menu.empty() && CodeWheel(by, qx, qy)) return 0; if (P.menu.empty() && (P.creator ? StudioWheel(by, qx, qy) : P.page == PAGE_EFFECTS && PersonalWheel(by, qx, qy))) return 0; } if (!P.menu.empty()) P.menu.clear(); P.scroll = std::clamp(P.scroll - GET_WHEEL_DELTA_WPARAM(wp) * .8f, 0.f, P.maxScroll); Repaint(); return 0;
    case WM_SYSKEYDOWN: if (wp == VK_F10 && GetKeyState(VK_SHIFT) < 0 && P.menu.empty() && P.keys && P.focus >= 0 && P.focus < (int)P.hits.size() && P.hits[P.focus].alt) { auto f = P.hits[P.focus].alt; f(); return 0; } break;      // como la tecla de menú
    case WM_KEYDOWN: {
        if (SeekKey(wp)) return 0;
        if (!P.edit.empty()) { if (P.creator && P.edit == L"#orden" && wp == VK_RETURN && Sheet && E.keyProp >= 0) { for (auto& h : P.hits) if (h.r.top > 170 && h.r.left > P.w / 2 - 300) { auto f = h.act; f(); Repaint(); return 0; } } if (P.creator && Sheet && wp == VK_ESCAPE) { CloseSheet(); return 0; } EditKey(wp); return 0; }
        if (CodeActive() && P.menu.empty() && !K_.on) { if (CodeKey(wp)) return 0; CodeFlush(); }
        if (wp == VK_ESCAPE && K_.on) { ClosePick(); return 0; } if (P.creator && P.menu.empty() && StudioKey(wp)) return 0; if (!P.creator && P.page == PAGE_EFFECTS && Z.tab != 4 && (wp == 'Z' || wp == 'Y') && GetKeyState(VK_CONTROL) < 0) { Undo_(wp == 'Y' || GetKeyState(VK_SHIFT) < 0); return 0; } if (wp == VK_ESCAPE && P.drawer) { P.drawer = false; Repaint(); return 0; }
        if (wp == 'V' && GetKeyState(VK_CONTROL) < 0) { if (OpenClipboard(w)) { HANDLE d = GetClipboardData(CF_HDROP); if (d) AddDrop((HDROP)d); CloseClipboard(); if (!d) PasteLink(); } return 0; }
        if ((wp == VK_LEFT || wp == VK_RIGHT) && P.keys && P.focus >= 0 && P.focus < (int)P.hits.size() && P.hits[P.focus].drag) { auto f = P.hits[P.focus].drag; f(std::clamp(P.hits[P.focus].at + (wp == VK_LEFT ? -.05f : .05f), 0.f, 1.f)); Repaint(); return 0; }
        if (!P.creator && P.page == PAGE_HOME && P.menu.empty() && !P.drawer) {
            if (wp == 'A' && GetKeyState(VK_CONTROL) < 0) { ChooseAll(); return 0; } if (wp == 'F' && GetKeyState(VK_CONTROL) < 0) { StartField(L"#buscar"); return 0; }
            if (!P.chosen.empty() && wp == VK_ESCAPE) { P.chosen.clear(); Repaint(); return 0; } if (!P.chosen.empty() && wp == VK_DELETE) { Remove(P.chosen); return 0; }
        }
        int n = (int)P.hits.size(); if (!n) return 0;
        if (wp == VK_ESCAPE && !P.menu.empty()) { P.menu.clear(); Repaint(); }
        else if (wp == VK_F2 && !P.creator && P.page == PAGE_HOME) { auto id = !P.over.empty() ? P.over : P.chosen.size() == 1 ? P.chosen[0] : std::wstring(); if (!id.empty() && id != L"original") StartEdit(id); }
        else if ((wp == VK_UP || wp == VK_DOWN) && P.keys && P.focus >= 0 && P.focus < n && P.menu.empty()) {      // al de arriba o al de abajo de verdad, no al siguiente de la lista
            auto a = P.hits[P.focus].r; float cx = (a.left + a.right) / 2, cy = (a.top + a.bottom) / 2, best = 1e9f; int to = -1; for (int i = 0; i < n; i++) { auto& q = P.hits[i].r; float dx = std::max({0.f, q.left - cx, cx - q.right}), dy = ((q.top + q.bottom) / 2 - cy) * (wp == VK_DOWN ? 1 : -1); if (dy < 6 || q.right - q.left > P.w * .9f) continue; if (float d = dy + dx * 2; d < best) { best = d; to = i; } }
            if (to >= 0) { P.focus = to; auto& h = P.hits[to]; if (h.scrolls) { if (h.r.bottom > P.clipBottom) P.scroll += h.r.bottom - P.clipBottom + 12; if (h.r.top < P.clipTop) P.scroll -= P.clipTop + 10 - h.r.top; } Repaint(); }
        }
        else if (wp == VK_ESCAPE && !P.creator) PostMessageW(w, WM_CLOSE, 0, 0);
        else if (wp == VK_TAB || wp == VK_RIGHT || wp == VK_DOWN || wp == VK_LEFT || wp == VK_UP) {
            bool back = wp == VK_LEFT || wp == VK_UP || (wp == VK_TAB && GetKeyState(VK_SHIFT) < 0);
            P.keys = true; P.focus = (P.focus + (back ? -1 : 1) + n) % n;
            auto& h = P.hits[P.focus]; if (h.scrolls) { if (h.r.bottom > P.clipBottom) P.scroll += h.r.bottom - P.clipBottom + 12; if (h.r.top < P.clipTop) P.scroll -= P.clipTop + 10 - h.r.top; }
            Repaint();
        } else if (wp == VK_RETURN || wp == VK_SPACE) { if (P.keys) Activate(P.focus); if (MSG c; wp == VK_SPACE) PeekMessageW(&c, w, WM_CHAR, WM_CHAR, PM_REMOVE); }      // ese espacio no es texto para el cuadro que se acabe de abrir
        else if ((wp == VK_DELETE || wp == VK_APPS) && P.menu.empty() && P.keys && P.focus >= 0 && P.focus < n && P.hits[P.focus].alt) { auto f = P.hits[P.focus].alt; f(); }
        return 0; }
    case WM_DROPFILES: {
        AddDrop((HDROP)wp); DragFinish((HDROP)wp); return 0; }
    case WMA_IMPORT:
        Reported((int)(LONG_PTR)wp, (Task*)lp); return 0;
    case WMA_NET: Arrived((int)wp, lp); return 0;
    case WMA_TUNED: { bool end = wp > 100; if (P.tuned < 0 || end) Refresh(); P.tuned = end ? -1 : (int)wp; Repaint(); return 0; }
    case WM_TIMER: {
        if (wp == 2) { Repaint(); return 0; }
        if (wp == 12) { KillTimer(w, 12); if (!P.asleep && !P.covered) Repaint(); return 0; }      // el decorado
        if (wp == 5) { KillTimer(w, 5); RECT r; GetClientRect(w, &r); InvalidateRect(w, nullptr, FALSE); return 0; }      // solo la barra de avance
        if (wp == 4) { KillTimer(w, 4); auto id = Z.id.empty() ? P.current : Z.id; DropFitted(id.substr(id.find(L':') + 1)); if (!InUse(id)) return 0; if (HANDLE a = Launch(L"--aplicar quieto")) CloseHandle(a); return 0; }      // la imagen fija de Windows, con el color nuevo
        if (wp == 3) { KillTimer(w, 3); P.later = false; if (HANDLE a = Switch()) CloseHandle(a); return 0; }
        if (wp == 7) { KillTimer(w, 7); Keep_(); return 0; }
        if (wp == 9) { if (E.open && E.dirty) SaveCreation(Rescue(), E.c); return 0; }      // por si se va la luz
        if (wp == 8) { KillTimer(w, 8); Repaint(); return 0; }
        if (wp == 10) {
            KillTimer(w, 10); AskSound(); int v = P.heard; if (!SoundOn()) return 0;
            Say(v == 4 ? Tr(L"Sonido encendido.", L"Sound is on.") : v > 4 ? std::wstring(Tr(L"Sonido encendido. ", L"Sound is on. ")) + SoundSaid(v) : v == 3 ? Tr(L"Sonido encendido. Se oye al ver el fondo; para oírlo siempre, «Sonar aunque se tape» en Ajustes.", L"Sound is on. You hear it when the wallpaper is in view; for always, \"Keep playing when covered\" in Settings.") : v == 2 ? Tr(L"Sonido encendido, pero calla mientras suene otra cosa.", L"Sound is on, but muted while something else plays.") : Tr(L"Sonido encendido. El fondo que tienes puesto no trae sonido.", L"Sound is on. The wallpaper in use has no sound.")); return 0;
        }
        if (wp == 11) { KillTimer(w, 11); if (AskSound()) Repaint(); return 0; }
        if (wp == 6) { KillTimer(w, 6); P.under = false; if (HANDLE a = Launch(L"--aplicar quieto")) CloseHandle(a); return 0; }
        if (IsIconic(w)) { if (P.rt && ++P.away > 6) DropTarget(); return 0; } P.away = 0;      // minimizada un rato: se devuelve hasta la gráfica
        if (P.covered && P.swap && !IsIconic(w) && P.swap->Present(0, DXGI_PRESENT_TEST) == S_OK) { P.covered = false; Stir(); Repaint(); }      // al destaparla despierta sola, sin esperar al ratón
        if (!P.asleep) { ULONGLONG t = GetTickCount64(); if (!P.touched) P.touched = t; bool idle = t - P.touched > (P.creator ? 60000u : 12000u), work = P.moving || P.press || P.busy || !Sm.now.empty() || !Sm.want.empty() || P.pad || P.drag || (P.creator && E.phase < 9) || (P.messageAt && t - P.messageAt < 6000); if ((idle || (P.covered && !Aside())) && !work) Doze(true); }
        if (!P.creator && !P.asleep && GetTickCount64() - P.born > 1500) { static bool day = false; if (!day) { day = true; Newest(); if (NewsDue()) LookNews(); } NextNotice(); }
        if (P.creator) { if (P.messageAt && GetTickCount64() - P.messageAt > 6000) { P.messageAt = 0; Repaint(); } return 0; }
        if (!P.asleep && AskSound()) Repaint();      // a la vista, siempre al día
        // Refresco del estado, solo con el panel abierto.
        DWORD_PTR s = (DWORD_PTR)-1; HWND h = Host();
        if (!h || !SendMessageTimeoutW(h, WMA_STATUS, 0, 0, SMTO_ABORTIFHUNG, 200, &s)) s = (DWORD_PTR)-1;
        auto was = P.on; if (P.edit.empty()) Sync(); if (was != P.on) Repaint();      // también si lo ha cambiado la rotación
        if ((int)s != P.state || (P.messageAt && GetTickCount64() - P.messageAt > 6000)) { P.state = (int)s; if (P.messageAt && GetTickCount64() - P.messageAt > 6000) P.messageAt = 0; Repaint(); }
        return 0; }
    case WM_SETTINGCHANGE: if (P.rt) Redye(); return 0;      // claro u oscuro, contraste alto o animaciones de Windows
    case WM_CLOSE: if (I_.busy) return 0;      // instalando: se cierra solo al acabar
       
        if (P.busy && MessageBoxW(w, Tr(L"Hay algo en marcha. ¿Pararlo y cerrar?", L"Something is still running. Stop it and close?"), APP_NAME, MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return 0;
        if (!MayLose()) return 0;
        P.asleep = true; Leaving(w); { auto t0 = GetTickCount64(); DestroyWindow(w); if (Tracing()) Log(L"destruir %d ms", int(GetTickCount64() - t0)); } return 0;
    case WM_DESTROY: if (WINDOWPLACEMENT pl{sizeof pl}; !P.creator && !Trial() && P.page != PAGE_SETUP && GetWindowPlacement(w, &pl)) { auto& q = pl.rcNormalPosition; wchar_t t[80]; swprintf_s(t, L"%ld,%ld,%ld,%ld,%d", q.left, q.top, q.right - q.left, q.bottom - q.top, pl.showCmd == SW_SHOWMAXIMIZED || (pl.flags & WPF_RESTORETOMAXIMIZED)); CfgSet(L"ventana", t); }      // se abrirá donde se dejó
        Leaving(w); P.asleep = true; Keep_(); StageQuiet(true); if (Tracing()) { double n = std::max(1., P.cost[3]); Log(L"panel: %d repintados, %.1f ms de media, %.1f ms el peor; componer %.1f, pintar %.1f, enviar %.1f", P.paints, P.spent / std::max(1, P.paints), P.worst, P.cost[0] / n, P.cost[1] / n, P.cost[2] / n); } if (P.later || P.under) if (HANDLE a = Launch(P.later ? L"--aplicar" : L"--aplicar quieto")) CloseHandle(a);
        if (P.busy) SetEvent(P.busy->stop); for (int i = 0; P.working && i < 60; i++) Sleep(50); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

static HANDLE Data = nullptr;      // pantallas, biblioteca y colores se leen en otro hilo mientras se preparan las letras y la ventana
static void Ready() { if (Data) { WaitForSingleObject(Data, INFINITE); CloseHandle(Data); Data = nullptr; } }
static bool Setup() { CfgOften = true;      // letras, tema y biblioteca: lo mismo para el panel y para Light Creator
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); D2D1_FACTORY_OPTIONS fo{}; D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, __uuidof(ID2D1Factory1), &fo, (void**)P.d2d.put());
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)P.dw.put()); CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(P.wic.put())); if (!P.d2d || !P.dw || !P.wic) return false;
    Data = CreateThread(nullptr, 0, [](void*) -> DWORD { CoInitializeEx(nullptr, COINIT_MULTITHREADED); Detect(); Refresh(); Theme(); if (!P.creator) FirstLeaves(); return 0; }, nullptr, 0, nullptr);
    auto font = [](Com<IDWriteTextFormat>& f, float s, DWRITE_FONT_WEIGHT w, const wchar_t* face = L"Segoe UI Variable Text") {
        P.dw->CreateTextFormat(face, nullptr, w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, s, L"es-ES", f.put()); if (!f) return;
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        DWRITE_TRIMMING t{DWRITE_TRIMMING_GRANULARITY_CHARACTER}; Com<IDWriteInlineObject> e; P.dw->CreateEllipsisTrimmingSign(f, e.put()); f->SetTrimming(&t, e);
    };
    font(P.title, 28, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Bahnschrift"); font(P.huge, 62, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Bahnschrift"); font(P.tiny, 11, DWRITE_FONT_WEIGHT_NORMAL); font(P.head, 16, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    font(P.mid, 14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD); font(P.body, 14, DWRITE_FONT_WEIGHT_NORMAL); font(P.small_, 11.5f, DWRITE_FONT_WEIGHT_NORMAL);
    font(P.wrap, 12.5f, DWRITE_FONT_WEIGHT_NORMAL); P.wrap->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    Com<IDWriteFontCollection> fc; UINT32 at; BOOL has = FALSE; P.dw->GetSystemFontCollection(fc.put()); if (fc) fc->FindFamilyName(L"Segoe Fluent Icons", &at, &has);
    auto icons = has ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets"; font(P.icon, 18, DWRITE_FONT_WEIGHT_NORMAL, icons); font(P.iconS, 13, DWRITE_FONT_WEIGHT_NORMAL, icons); font(P.iconL, 21, DWRITE_FONT_WEIGHT_NORMAL, icons);
    P.d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0, P.round.put());
    P.d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND, 10, D2D1_DASH_STYLE_DASH), nullptr, 0, P.dash.put());
    MotionNow(); return true;
}
static void Edge_() { BOOL dark = !Pale; DwmSetWindowAttribute(P.wnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark); COLORREF edge = Pale ? RGB(0xC6, 0xCA, 0xD6) : RGB(0x34, 0x37, 0x42); DwmSetWindowAttribute(P.wnd, DWMWA_BORDER_COLOR, &edge, sizeof edge); }      // el marco que pone Windows, a juego
static void Dress_() { Edge_(); MARGINS all{0, 0, 0, 1}; DwmExtendFrameIntoClientArea(P.wnd, &all); SetWindowPos(P.wnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED); }
static void Reveal() {      // la ventana aparece ya dibujada
    BOOL on = TRUE; DwmSetWindowAttribute(P.wnd, DWMWA_CLOAK, &on, sizeof on); if (Tracing()) SetWindowPos(P.wnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); else ShowWindow(P.wnd, SW_SHOW);
    Paint(); on = FALSE; DwmSetWindowAttribute(P.wnd, DWMWA_CLOAK, &on, sizeof on); if (!Tracing()) SetForegroundWindow(P.wnd);
}
static HANDLE Only = nullptr;
bool Already(const wchar_t* cls, int kind, const std::wstring& arg) {
    for (int i = 0; i < 250; i++) {
        HANDLE h = CreateMutexW(nullptr, FALSE, (std::wstring(L"Local\\") + cls).c_str()); if (GetLastError() != ERROR_ALREADY_EXISTS) { Only = h; return false; } CloseHandle(h);
        if (HWND w = OpenWindow_(cls)) {
            DWORD pid = 0; GetWindowThreadProcessId(w, &pid); AllowSetForegroundWindow(pid); if (IsIconic(w)) ShowWindowAsync(w, SW_RESTORE); SetForegroundWindow(w);
            if (!arg.empty()) { COPYDATASTRUCT c{ULONG_PTR(kind), DWORD((arg.size() + 1) * 2), (void*)arg.c_str()}; DWORD_PTR r; SendMessageTimeoutW(w, WM_COPYDATA, 0, (LPARAM)&c, SMTO_ABORTIFHUNG, 8000, &r); return true; }
            return true;
        }
        Sleep(20);      // la otra está naciendo, o cerrándose
    }
    return false;
}
void Leaving(HWND w) { SetPropW(w, L"adios", (HANDLE)1); BOOL gone = TRUE; DwmSetWindowAttribute(w, DWMWA_CLOAK, &gone, sizeof gone); if (Only) { CloseHandle(Only); Only = nullptr; } auto t0 = GetTickCount64(); ShowWindow(w, SW_HIDE); if (Tracing()) Log(L"cerrando: ocultar %d ms", int(GetTickCount64() - t0)); }      // se quita de la vista ya; lo que falte por guardar se termina después
HWND OpenWindow_(const wchar_t* cls) { for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, cls, nullptr)) != nullptr;) if (!GetPropW(w, L"adios")) return w; return nullptr; }
int RunPanel(HINSTANCE hi, const std::wstring& add, bool setup) {
    if (Already(PANEL_CLASS, 1, add)) return 0; ULONGLONG t0 = GetTickCount64(); WakeEarly(); if (!Setup()) return 1; if (Tracing()) Log(L"preparado en %d ms", int(GetTickCount64() - t0));

    WNDCLASSW wc{}; wc.lpfnWndProc = PanelProc; wc.hInstance = hi; wc.lpszClassName = PANEL_CLASS;
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassW(&wc);
    P.dpi = GetDpiForSystem() / 96.f; RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int W = std::min<int>(int(1280 * P.dpi), wa.right - wa.left), T = std::min<int>(int(800 * P.dpi), wa.bottom - wa.top);
    P.wnd = CreateWindowExW(WS_EX_ACCEPTFILES, PANEL_CLASS, APP_NAME, (WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN) & ~WS_SYSMENU, Aside() ? GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) - 2 : (wa.right + wa.left - W) / 2, (wa.bottom + wa.top - T) / 2, W, T, nullptr, nullptr, hi, nullptr);
    if (setup) { P.page = PAGE_SETUP; if ((I_.had = Exists(InstallDir() + L"LightWallpapers.exe"))) { I_.start = Autostart(); I_.icon = false; } }
    int big = 0; if (RECT q{}, hit{}; !setup && !Aside() && swscanf_s(CfgGet(L"ventana", L"").c_str(), L"%ld,%ld,%ld,%ld,%d", &q.left, &q.top, &q.right, &q.bottom, &big) >= 4 && q.right > 300 && q.bottom > 300 && q.right < 20000 && q.bottom < 20000) { q.right += q.left; q.bottom += q.top; for (auto& m : Monitors()) if (IntersectRect(&hit, &q, &m.work) && hit.right - hit.left > 200 && hit.bottom - hit.top > 200 && hit.top == q.top) { SetWindowPos(P.wnd, nullptr, q.left, q.top, q.right - q.left, q.bottom - q.top, SWP_NOZORDER | SWP_NOACTIVATE); break; } }      // solo si ese sitio sigue existiendo y se puede agarrar
    Dress_();
    Ready(); StageTune(); P.anim[L"pagina"] = 0; PanelProc(P.wnd, WM_TIMER, 1, 0); SetTimer(P.wnd, 1, 700, nullptr);
    Reveal();
    if (big) ShowWindow(P.wnd, SW_MAXIMIZE); if (Tracing()) Log(L"panel listo en %d ms", int(GetTickCount64() - t0));
    if (!setup && P.current.empty()) { UpdateWindow(P.wnd); auto was = CfgGet(L"puesto", L""); Use(std::any_of(P.items.begin(), P.items.end(), [&](auto& i) { return i.id == was; }) ? was : L"escena:ondas"); }     // primera vez: empieza con el mar de puntos, o con el que llevaba la copia
    if (!add.empty()) { Outside = true; Add(add); Outside = false; }
    SweepTemp(); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    Bye();
}

// «¿Qué quieres hacer?»: se escribe con las palabras de cada uno y se hace. Ctrl+K, o F1 para las guías. Es parte de panel.cpp.
// Las órdenes y sus sinónimos están en ordenes.h, y cómo se entiende lo escrito, en entender.h. Aquí: qué hace cada una y cómo se enseña.
#include "ordenes.h"

enum { DE_ORDER, DE_GUIDE, DE_PAPER, DE_IDEA, DE_OVER, DE_FX, DE_STYLE, DE_SHOP };
struct Wish { int kind, ref; const wchar_t* icon; std::wstring name, hint, id; Named known; float bias; };
static struct { bool on = false, guides = false; std::vector<Wish> all; std::vector<int> found; std::wstring asked; Ask q; int sel = 0, top = 0, rows = 7; D2D1_POINT_2F at{}; } Bk;

static void SeekFind() {      // solo al abrir y cuando cambia lo escrito
    auto& t = P.field[L"#accion"]; Bk.asked = t; Bk.q = Understand(t); Bk.sel = Bk.top = 0; Bk.found.clear(); if (!Simple(t).empty()) Bk.guides = false;
    if (Bk.guides) { for (int k = 0; k < (int)Bk.all.size(); k++) if (Bk.all[k].kind == DE_GUIDE) Bk.found.push_back(k); return; }
    if (Bk.q.empty()) {      // sin escribir nada: lo que más se usa
        auto put = [](int kind, int ref) { for (int k = 0; k < (int)Bk.all.size(); k++) if (Bk.all[k].kind == kind && (kind == DE_ORDER ? kOrders[Bk.all[k].ref].id : Bk.all[k].ref) == ref) { Bk.found.push_back(k); return; } };
        if (!CfgInt(L"guiado", 0)) put(DE_GUIDE, 0);
        for (int id : {OR_ADD, OR_SURPRISE, OR_NEXT, OR_CUSTOM, OR_SOUND, OR_SAVER, OR_GUIDES, OR_STILL}) put(DE_ORDER, id);
        return;
    }
    std::vector<std::pair<float, int>> v; for (int k = 0; k < (int)Bk.all.size(); k++) if (float s = Score(Bk.q, Bk.all[k].known); s > .44f) v.push_back({s + Bk.all[k].bias, k});
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; }); for (auto& [s, k] : v) if (Bk.found.size() < 30) Bk.found.push_back(k);
    Bk.found.push_back(int(Bk.all.size()) - 1);      // y siempre, buscarlo en la galería
}
static void OpenSeek(bool guides = false) {
    if (P.creator || P.page == PAGE_SETUP || I_.busy) return;
    EndEdit(true); P.menu.clear(); P.drawer = false; if (K_.on) ClosePick();
    auto add = [](int kind, int ref, const wchar_t* icon, std::wstring name, std::wstring hint, const std::wstring& more, float bias = 0, std::wstring id = {}) { auto known = Learn(name, more); Bk.all.push_back({kind, ref, icon, std::move(name), std::move(hint), std::move(id), std::move(known), bias}); };
    Bk.all.clear(); Bk.guides = guides; P.field[L"#accion"].clear();
    for (int k = 0; k < (int)std::size(kOrders); k++) { auto& o = kOrders[k]; if (o.id == OR_SYNC && !Many()) continue; add(DE_ORDER, k, o.icon, Tr(o.es, o.en), o.setting >= 0 ? kSettings[o.setting].help : L"", std::wstring(Tr(o.en, o.es)) + L" " + o.more, o.bias); }
    for (int k = 0; k < (int)Guides().size(); k++) { auto& g = Guides()[k]; if (!g.studio) add(DE_GUIDE, k, g.icon, Tr(g.es, g.en), Tr(L"Guía: te lo enseño paso a paso", L"Guide: I show you step by step"), std::wstring(L"guia ayuda como aprender tutorial enseñame guide help how ") + g.more, -.04f); }
    for (auto& i : P.items) if (i.id != L"original") add(DE_PAPER, 0, L"\xE91B", i.title, Tr(L"Tuyo: un clic y puesto", L"Yours: one click and it's on"), L"fondo wallpaper", .03f, i.id);
    for (int k = 0; k < Ideas(); k++) add(DE_IDEA, k, L"\xE91B", IdeaName(k), Tr(L"Fondo de la casa: un clic y puesto", L"House wallpaper: one click and it's on"), std::wstring(kIdeas[k].es) + L" " + kIdeas[k].en + L" fondo wallpaper", .01f);
    for (int k = 0; k < (int)std::size(kExtras); k++) add(DE_OVER, k, L"\xE710", std::wstring(Tr(L"Poner encima: ", L"Put on top: ")) + Tr(kExtras[k].es, kExtras[k].en), Tr(L"Sobre el fondo que ves", L"Over the wallpaper in view"), std::wstring(kExtras[k].es) + L" " + kExtras[k].en + L" añadir encima fondo", -.01f);
    for (int k = 0; k < kFxCount; k++) add(DE_FX, k, L"\xE9E9", std::wstring(Tr(L"Efecto: ", L"Effect: ")) + kFx[k].name, kFxGroups[kFx[k].group], L"efecto filtro effect filter", -.03f);
    for (int k = 0; k < (int)std::size(kStyles); k++) add(DE_STYLE, k, L"\xE790", std::wstring(Tr(L"Estilo: ", L"Style: ")) + Tr(kStyles[k].es, kStyles[k].en), Tr(L"Cambia el aspecto de esta ventana", L"Changes the look of this window"), std::wstring(kStyles[k].es) + L" " + kStyles[k].en + L" estilo tema aspecto ventana style theme look window" + (kStyles[k].ink == INK_PALE ? L" claro blanco light" : L" oscuro dark"), -.03f);
    add(DE_SHOP, 0, L"\xE721", L"", Tr(L"Fondos compartidos por otras personas", L"Wallpapers shared by other people"), L"");
    Bk.on = true; Bk.at = P.at; P.keys = false; P.hot = -1; P.anim[L"busca"] = 0; StartField(L"#accion"); SeekFind(); Repaint();
}
static void CloseSeek() { Bk.on = false; if (P.edit == L"#accion") P.edit.clear(); P.hot = -1; Repaint(); }
static void GoPage(int page, int part = -1) { EndEdit(true); Keep_(); P.share.clear(); P.chosen.clear(); P.page = page; if (part >= 0) { P.part = part; P.anim[L"hojea"] = 0; } P.scroll = 0; P.anim[L"desplaza"] = 0; P.anim[L"pagina"] = 0; if (page == PAGE_EFFECTS) if (auto id = P.on.empty() ? P.current : P.on[std::clamp(P.target, 0, (int)P.on.size() - 1)]; !id.empty()) Customise(id); Repaint(); }      // «Personalizar» se abre siempre con el fondo que se está viendo

// ---------- Números ----------
static int SeekFps() { int n = Bk.q.number; return n <= 0 ? 0 : n <= 26 ? 24 : n <= 44 ? 30 : 60; }
static int SeekEvery() { int m = Bk.q.minutes; if (m < 0) return 0; return m <= 9 ? 5 : m <= 34 ? 15 : m <= 720 ? 60 : 1440; }      // los tiempos que hay
static int SeekVolume() {
    if (Bk.q.number >= 0) return std::min(Bk.q.number, 100);
    int now = SoundOn() ? std::clamp(CfgInt(L"volumen", 50), 0, 100) : 0;
    for (auto& w : Bk.q.words) { if (OneOf(L"sube subir subelo mas alto fuerte louder up", w)) return std::min(100, now + 20); if (OneOf(L"baja bajar bajalo bajo flojo quieter down", w)) return std::max(0, now - 20); }
    return -1;
}
static std::wstring SeekName(const Wish& d) {
    if (d.kind == DE_SHOP) return Tr(L"Buscar «", L"Search the Gallery for \"") + P.field[L"#accion"] + Tr(L"» en la Galería", L"\"");
    if (d.kind != DE_ORDER) return d.name;
    switch (kOrders[d.ref].id) {
    case OR_VOLUME: if (int v = SeekVolume(); v >= 0) return Tr(L"Volumen del fondo al ", L"Wallpaper volume at ") + std::to_wstring(v) + L" %"; break;
    case OR_FPS: if (int f = SeekFps()) return Tr(L"Fluidez a ", L"Smoothness at ") + std::to_wstring(f) + Tr(L" imágenes por segundo", L" frames per second"); break;
    case OR_ROTATE: if (int m = SeekEvery()) return std::wstring(Tr(L"Cambiar de fondo cada ", L"Change the wallpaper every ")) + (m == 1440 ? Tr(L"día", L"day") : m == 60 ? Tr(L"hora", L"hour") : m == 15 ? Tr(L"15 minutos", L"15 minutes") : Tr(L"5 minutos", L"5 minutes")); break;
    }
    return d.name;
}

// ---------- Por qué no va ----------
static void WhyStill() {      // se mira qué pasa de verdad; si se puede arreglar sin preguntar, se arregla
    DWORD_PTR s = (DWORD_PTR)-1; HWND h = Host(); if (h && !SendMessageTimeoutW(h, WMA_STATUS, 0, 0, SMTO_ABORTIFHUNG, 400, &s)) s = (DWORD_PTR)-1;
    if (!h) { if (HANDLE p = Launch(L"--silencio")) CloseHandle(p); Say(Tr(L"La parte que mueve el fondo estaba cerrada. Ya la he abierto.", L"The part that moves the wallpaper was closed. It is open again.")); return; }
    P.state = int(s);
    switch (P.state) {
    case HS_MANUAL: kSettings[2].flip(); Say(Tr(L"Estaba en pausa. Ya se mueve.", L"It was paused. It moves again.")); return;
    case HS_STATIC: Say(Tr(L"Has puesto una imagen fija. En Personalizar → Color, «Dar vida a la imagen» la mueve.", L"You are using a still picture. In Customise → Colour, \"Bring the picture to life\" makes it move.")); return;
    case HS_BATTERY: GoPage(PAGE_SETTINGS, 1); Say(Tr(L"Está parado porque el PC va con batería. Se cambia aquí, en «Con batería».", L"It rests because the PC is on battery. Change it here, in \"On battery\".")); return;
    case HS_RULE: GoPage(PAGE_SETTINGS, 1); Say(Tr(L"Está parado por un programa de tu lista. Se cambia aquí, en «Según el programa».", L"It rests because of an app on your list. Change it here, in \"Depending on the app\".")); return;
    case HS_ERROR: Use(P.current); Say(Tr(L"Se paró por un fallo. Lo estoy poniendo otra vez; si se repite, pulsa F1 y escribe «fallo».", L"An error stopped it. I am setting it again; if it happens again, press F1 and type \"problem\".")); return;
    case HS_PLAYING: Say(Tr(L"Se está moviendo ahora mismo. Win+D aparta las ventanas para verlo.", L"It is moving right now. Win+D clears the windows so you can see it.")); return;
    }
    Say(CfgInt(L"ahorro", 0) ? Tr(L"Descansa porque hay ventanas delante: tienes puesto «Animar solo sin ventanas».", L"It rests because there are windows in front: \"Only without windows\" is on.") : Tr(L"Descansa mientras no se ve, para no gastar. Al apartar las ventanas (Win+D) se mueve.", L"It rests while out of sight, to save power. Clear the windows (Win+D) and it moves."));
}
static void WhySilent() { if (!SoundOn()) { kSettings[18].flip(); SetTimer(P.wnd, 10, 900, nullptr); Say(Tr(L"El sonido estaba apagado. Ya está encendido.", L"Sound was off. It is on now.")); return; } AskSound(); Say(SoundSaid(P.heard)); }

// ---------- Hacerlo ----------
static std::wstring Shown_() { return P.on.empty() ? P.current : P.on[std::clamp(P.target, 0, (int)P.on.size() - 1)]; }
static void SeekOrder(const OrderDef& o) {
    if (o.setting >= 0) {
        auto& s = kSettings[o.setting]; bool now = s.get(), to = Wanted(Bk.q, now, o.reverse);
        if (o.id == OR_DARK && !Bk.q.will) for (auto& w : Bk.q.words) if (OneOf(L"claro blanco light", w)) to = false;
        if (to != now) { s.flip(); Known.clear(); } auto name = std::wstring(L"«") + s.name + L"»"; Say(to == now ? name + Tr(L" ya estaba así.", L" was already so.") : name + (to ? Tr(L": activado.", L": on.") : Tr(L": desactivado.", L": off."))); return;
    }
    switch (o.id) {
    case OR_NEXT: if (HANDLE h = Launch(L"--siguiente")) CloseHandle(h); break;
    case OR_BACK: if (HANDLE h = Launch(L"--anterior")) CloseHandle(h); break;
    case OR_ADD: GoPage(PAGE_HOME); Browse(); break;
    case OR_FOLDER: GoPage(PAGE_HOME); Folder(); break;
    case OR_LINK: GoPage(PAGE_HOME); PasteLink(); break;
    case OR_BRING: OpenBring(); break;
    case OR_SURPRISE: { LARGE_INTEGER t; QueryPerformanceCounter(&t); PutIdea(int(ULONGLONG(t.QuadPart) / 7 % Ideas())); break; }
    case OR_CUSTOM: Customise(Shown_()); break;
    case OR_CREATE: GoPage(PAGE_CREATE); break;
    case OR_BLANK: OpenCreator(L"blanco"); break;
    case OR_VOLUME: if (int v = SeekVolume(); v >= 0) { PutVolume(v); Tune(); SoundSoon(); Say(Tr(L"Volumen del fondo: ", L"Wallpaper volume: ") + std::to_wstring(v) + L" %."); } else GoPage(PAGE_SETTINGS, 2); break;
    case OR_FPS: if (int f = SeekFps()) { CfgSet(L"fps", std::to_wstring(f)); Tell(WMA_RELOAD); Say(Tr(L"Fluidez: ", L"Smoothness: ") + std::to_wstring(f) + L" fps."); } else GoPage(PAGE_SETTINGS, 0); break;
    case OR_ROTATE: if (int m = SeekEvery()) { CfgSet(L"rotado", std::to_wstring(Minutes())); CfgSet(L"rotar", std::to_wstring(m)); Tell(WMA_RELOAD); Say(Tr(L"Hecho. Pasará por tus favoritos; se cambia en Ajustes.", L"Done. It goes through your favourites; change it in Settings.")); } else GoPage(PAGE_SETTINGS, 0); break;
    case OR_SAVER: case OR_BALANCED: case OR_BEST: SetProfile(o.id == OR_SAVER ? 0 : o.id == OR_BALANCED ? 1 : 2); Say(o.id == OR_SAVER ? Tr(L"Modo ahorro puesto: gasta lo mínimo.", L"Saver mode is on: it uses the minimum.") : o.id == OR_BALANCED ? Tr(L"Modo equilibrado puesto.", L"Balanced mode is on.") : Tr(L"Máxima calidad puesta. Gasta algo más.", L"Best quality is on. It uses a bit more.")); break;
    case OR_STILL: WhyStill(); break;
    case OR_SILENT: WhySilent(); break;
    case OR_GUIDES: OpenSeek(true); break;
    case OR_HINTS: Hints(); break;
    case OR_SIZE: GrowBy(1); break;
    case OR_HOME: GoPage(PAGE_HOME); break;
    case OR_GALLERY: GoPage(PAGE_GALLERY); break;
    case OR_SCREENS: GoPage(PAGE_SCREENS); break;
    case OR_SETTINGS: GoPage(PAGE_SETTINGS); break;
    case OR_PERF: GoPage(PAGE_SETTINGS, 1); break;
    case OR_LOOKS: GoPage(PAGE_SETTINGS, 4); break;
    case OR_PALE: case OR_NIGHT: Restyle({{L"tinta", o.id == OR_PALE ? INK_PALE : INK_LIT}}); break;
    case OR_CHANCE: Chance(); break;
    case OR_ABOUT: GoPage(PAGE_ABOUT); break;
    case OR_BACKUP: Backup(); break;
    case OR_RESTORE: Recover(); break;
    case OR_UPDATE: GoPage(PAGE_SETTINGS, 5); LookNews(); break;
    case OR_BUG: ReportBug(); break;
    case OR_FILES: CreateDirectoryW(LibraryDir().c_str(), nullptr); ShellExecuteW(P.wnd, L"open", LibraryDir().c_str(), nullptr, nullptr, SW_SHOW); break;
    case OR_SHORTCUT: MakeShortcut(); break;
    case OR_MINE: Restore(); break;      // pregunta antes
    }
}
static void SeekDo(int at) {
    if (at < 0 || at >= (int)Bk.found.size()) return; auto d = Bk.all[Bk.found[at]]; auto typed = P.field[L"#accion"]; CloseSeek();
    if (d.kind == DE_ORDER) { SeekOrder(kOrders[d.ref]); return; }
    if (d.kind == DE_GUIDE) { StartGuide(d.ref); return; }
    if (d.kind == DE_PAPER) { Use(d.id); Say(Tr(L"Puesto: ", L"Set: ") + d.name + L"."); return; }
    if (d.kind == DE_IDEA) { PutIdea(d.ref); return; }
    if (d.kind == DE_STYLE) { auto& s = kStyles[d.ref]; Restyle({{L"tema", s.hue}, {L"tinta", s.ink}, {L"ambiente", s.air}, {L"esquinas", s.round}}); return; }
    if (d.kind == DE_SHOP) { GoPage(PAGE_GALLERY); P.field[L"#galeria"] = typed; return; }
    auto id = Shown_(); if (id == L"original") { GoPage(PAGE_HOME); Say(Tr(L"Elige antes un fondo: el que tenías en Windows se deja como está.", L"Choose a wallpaper first: the one you had in Windows is left as it is.")); return; }
    Customise(id); if (d.kind == DE_OVER) { Z.tab = 3; PutOver(d.ref); return; }
    Z.tab = 2; auto& l = Z.c.layers[0]; if (l.fx.size() >= 24) { Say(Tr(L"Ya hay 24 efectos: quita alguno antes.", L"There are 24 effects already: remove one first.")); return; } Before(L""); l.fx.push_back(NewFx(d.ref)); FxOpen = (int)l.fx.size() - 1; Shown();
}

// ---------- Teclas y ratón ----------
static void SeekMove(int by) { int n = (int)Bk.found.size(); if (!n) return; Bk.sel = (Bk.sel + by + n) % n; Bk.top = std::clamp(Bk.top, std::max(0, Bk.sel - Bk.rows + 1), Bk.sel); Repaint(); }
static bool SeekKey(WPARAM k) {      // verdadero si la tecla era para aquí
    bool ctrl = GetKeyState(VK_CONTROL) < 0;
    if (!Bk.on) {
        if (k == VK_ESCAPE && Gu.on >= 0 && P.menu.empty() && P.edit.empty() && !K_.on) { EndGuide(false); return true; }
        if (P.creator) return false; if (k == 'K' && ctrl) { OpenSeek(); return true; } if (k == VK_F1) { OpenSeek(true); return true; } return false;
    }
    if (P.edit != L"#accion") { StartField(L"#accion"); P.all = false; }
    if (k == VK_ESCAPE || (k == 'K' && ctrl)) CloseSeek(); else if (k == VK_UP || k == VK_DOWN) SeekMove(k == VK_UP ? -1 : 1); else if (k == VK_PRIOR || k == VK_NEXT) { Bk.sel = std::clamp(Bk.sel + (k == VK_PRIOR ? -Bk.rows : Bk.rows), 0, std::max(0, (int)Bk.found.size() - 1)); SeekMove(0); } else if (k == VK_TAB) SeekMove(GetKeyState(VK_SHIFT) < 0 ? -1 : 1); else if (k == VK_RETURN) SeekDo(Bk.sel); else EditKey(k);
    return true;
}
static bool SeekWheel(int by) { if (!Bk.on) return false; Bk.top = std::clamp(Bk.top - (by > 0 ? 1 : -1), 0, std::max(0, (int)Bk.found.size() - Bk.rows)); Bk.sel = std::clamp(Bk.sel, Bk.top, Bk.top + Bk.rows - 1); Repaint(); return true; }

// ---------- Dibujo ----------
static void DrawSeek() {
    if (!Bk.on) return; if (!P.ghost && P.active && P.edit != L"#accion") { StartField(L"#accion"); P.all = false; } if (P.field[L"#accion"] != Bk.asked) SeekFind();
    P.hits.clear(); P.told.clear(); AddHit({0, 0, P.w, P.h}, CloseSeek); float k = To(L"busca", 1), w = std::min(660.f, P.w - 80), x = (P.w - w) / 2, y = std::max(60.f, P.h * .13f) - (1 - k) * 14, rh = 54; Fill({0, 0, P.w, P.h}, 0, Raw(0, .62f * k));
    Bk.rows = std::clamp(int((P.h - y - 146) / rh), 3, 7); int n = (int)Bk.found.size(), shown = std::min(n, Bk.rows); Bk.top = std::clamp(Bk.top, 0, std::max(0, n - Bk.rows)); float h = 78 + shown * rh + 38; D2D1_RECT_F b{x, y, x + w, y + h};
    Halo({x + w / 2, y + 30}, w * .72f, 210, kAcc, .22f * k); for (int g = 10; g > 0; g--) Stroke({b.left - g, b.top - g + 5, b.right + g, b.bottom + g + 5}, 18.f + g, Raw(0, .07f * k), 2); Fill(b, 18, C(Blend(kInk, 0xFFFFFF, .085f), k)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 18, C(0xFFFFFF, .11f * k), 1); AddHit(b, [] { P.inBox = true; });
    Field(L"#accion", Bk.guides ? Tr(L"Elige una guía, o escribe qué quieres hacer", L"Choose a guide, or type what you want to do") : Tr(L"¿Qué quieres hacer? Escríbelo como te salga", L"What do you want to do? Type it your way"), L"\xE721", {x + 14, y + 14, x + w - 14, y + 62}); y += 72; bool moved = P.at.x != Bk.at.x || P.at.y != Bk.at.y;
    for (int r = 0; r < shown; r++) {
        int at = Bk.top + r; auto& d = Bk.all[Bk.found[at]]; D2D1_RECT_F q{x + 10, y + r * rh, x + w - 10, y + r * rh + rh - 4}; int i = AddHit(q, [at] { SeekDo(at); }); if (P.hot == i && moved && !P.ghost) { Bk.sel = at; Bk.at = P.at; } bool sel = at == Bk.sel; float in = std::clamp(k * 1.6f - r * .08f, 0.f, 1.f);
        if (sel) { Fill(q, 11, C(kAcc, .20f * in)); Stroke({q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f}, 11, C(kAcc, .55f * in), 1); }
        D2D1_RECT_F t{q.left + 8, q.top + 7, q.left + (d.kind == DE_PAPER ? 72.f : 44.f), q.bottom - 7}; auto p = d.kind == DE_PAPER ? ThumbOf(d.id) : nullptr; Fill(t, 8, C(0xFFFFFF, .07f * in)); if (p) Pic(p, t, t, 8, in); else Text(d.icon, P.icon, {t.left, t.top + 8, t.right, t.bottom}, C(sel ? kGlow : kLabel, in), CENTER);
        bool sw = d.kind == DE_ORDER && kOrders[d.ref].setting >= 0; float x0 = t.right + 13, x1 = q.right - (sw ? 62.f : sel ? 74.f : 14.f); Text(SeekName(d), P.mid, {x0, q.top + (d.hint.empty() ? 15.f : 6.f), x1, q.bottom}, C(kText, in)); if (!d.hint.empty()) Text(d.hint, P.body, {x0, q.top + 26, x1, q.bottom}, C(kDim, .9f * in));
        if (sw) { auto& s = kSettings[kOrders[d.ref].setting]; Toggle(std::wstring(L"bus") + s.name, Got(s), q.right - 12, (q.top + q.bottom) / 2); } else if (sel) { D2D1_RECT_F e{q.right - 64, q.top + 13, q.right - 12, q.bottom - 13}; Fill(e, 7, C(0xFFFFFF, .11f)); Text(Tr(L"Intro", L"Enter"), P.small_, {e.left, e.top + 4, e.right, e.bottom}, C(kText), CENTER); }
    }
    y += shown * rh; if (n > Bk.rows) { float all = shown * rh - 4, bar = all * shown / n, yy = y - shown * rh + (all - bar) * Bk.top / std::max(1, n - Bk.rows); Fill({x + w - 6, yy, x + w - 3, yy + bar}, 1.5f, C(0xFFFFFF, .22f)); }
    Text(Tr(L"Flechas para moverte  ·  Intro para hacerlo  ·  Esc para cerrar  ·  F1, guías", L"Arrows to move  ·  Enter to do it  ·  Esc to close  ·  F1, guides"), P.small_, {x + 20, y + 10, x + w - 20, y + 30}, C(kDim, .85f * k), CENTER);
}
static void SeekDoor(float from) {      // su sitio en la barra de arriba, entre las páginas y los botones de la ventana
    float end = P.w - 160; bool wide = end - from > 176; float w = wide ? std::min(236.f, end - from) : 40; if (end - from < 40) return; D2D1_RECT_F b{end - w, 13, end, 47}; int i = AddHit(b, [] { OpenSeek(); }); float hot = To(L"puertabusca", P.hot == i ? 1.f : 0.f);
    Fill(b, 17, C(0xFFFFFF, .075f + .06f * hot)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 17, C(0xFFFFFF, .10f + .14f * hot), 1); Text(L"\xE721", P.iconS, {b.left + 12, b.top + 11, b.left + 28, b.bottom}, C(kLabel), CENTER); if (!wide) TipOn(i, L"accion");
    if (wide) { Text(Tr(L"¿Qué quieres hacer?", L"What do you need?"), P.body, {b.left + 37, b.top + 7, b.right - 54, b.bottom}, Mix(0xBDC2D1, 0xFFFFFF, hot)); Text(L"Ctrl+K", P.small_, {b.right - 56, b.top + 9, b.right - 14, b.bottom}, C(kDim), RIGHT); } FocusRing(i, b, 17);
}

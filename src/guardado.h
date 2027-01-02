// El guardado en la nube dentro de la ventana: encenderlo, abrirlo en otro PC, traer lo que haya y guardar solo cuando algo cambia. Lo incluye cuenta.h.
// Qué se guarda y cómo se junta con lo de aquí lo decide copia.h (KeepPack y KeepJoin); el cifrado y las peticiones, nube.cpp. Nada de este PC se borra desde aquí.
// Si no se ha encendido nunca en este PC, no se pregunta nada al servidor.
#include "nube.h"
enum { N_ASK, N_NONE, N_BAD, N_OK };      // sin mirar, el servidor no la tiene, no contesta, mirada
static struct {
    int look = N_ASK, left = 0; Vault v; Fault why; bool busy = false, down = false, due = false; ULONGLONG missing = 0, seen = 0, stirred = 0, wait = 0; size_t mark = 0; std::atomic<int> part{0}; HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, nullptr); std::function<void()> halted;      // halted: qué recoger si se pulsa «Parar» mientras se copian a la biblioteca. down: trayendo, no guardando; left: fondos que no caben; seen, stirred y due: qué había al mirar la carpeta, cuándo cambió y si falta guardarlo; mark: lo último guardado
    void Clear() { SetEvent(stop); look = N_ASK; left = 0; v = {}; why = {}; missing = seen = stirred = wait = 0; mark = 0; due = false; }
} Nb;
static std::wstring VaultMark() { return DataDir() + L"nube-" + CloudUser() + L".dat"; }
static bool VaultMine() { return CloudIn() && Exists(VaultMark()); }      // en este PC se ha encendido o abierto alguna vez

// ---------- Qué hay aquí ----------
struct Bale { std::string text; std::vector<VaultFile> files; size_t mark = 0; };
static std::string Plain_(const std::string& s) { return s; } static std::string Plain_(const std::wstring& s) { return Utf8(s); }
static std::shared_ptr<Bale> Baled() {
    auto s = KeepPack(); auto b = std::make_shared<Bale>(); b->text = Plain_(s.settings); std::string all = b->text;
    for (auto& [path, size] : s.files) { VaultFile f; f.file = path; f.id = path.substr(path.find_last_of(L'\\') + 1); if (!f.id.rfind(L"_p_", 0)) continue; /* la imagen fija de una creación se rehace sola */ f.size = size; WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a); all += "|" + Utf8(f.id) + "|" + std::to_string(size) + "|" + std::to_string(ULONGLONG(a.ftLastWriteTime.dwHighDateTime) << 32 | a.ftLastWriteTime.dwLowDateTime); b->files.push_back(std::move(f)); }
    b->mark = std::hash<std::string>()(all); return b;
}
static ULONGLONG Stamp_() {      // lo que cuesta nada mirar: si no cambia ni la carpeta ni config.ini, no hay nada que guardar
    ULONGLONG r = 0; for (auto& p : {DataDir() + L"config.ini", LibraryDir().substr(0, LibraryDir().size() - 1)}) { WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a); r = r * 31 + (ULONGLONG(a.ftLastWriteTime.dwHighDateTime) << 32 | a.ftLastWriteTime.dwLowDateTime); } return r | 1;
}
// Lo que se quita de este PC a propósito no vuelve solo porque otro PC aún lo tenga. Con «Traer» sí.
static std::wstring GoneKey(std::wstring name, ULONGLONG size) { CharLowerBuffW(name.data(), (DWORD)name.size()); return std::to_wstring(std::hash<std::wstring>()(name + L"|" + std::to_wstring(size))); }
static void NoteGone(const std::wstring& path, ULONGLONG size) { if (VaultMine()) CfgPut(L"quitados", GoneKey(path.substr(path.find_last_of(L'\\') + 1), size), L"1"); }
static bool SafeName(const std::wstring& s) {      // el nombre viene de fuera: solo uno de archivo y de un tipo que el programa abre
    if (s.empty() || s.size() > 200 || s[0] == L'.' || s.back() == L' ' || s.back() == L'.' || s.find_first_of(L"<>:\"/\\|?*") != s.npos || std::any_of(s.begin(), s.end(), [](wchar_t c) { return c < 32; })) return false; auto d = s.find_last_of(L'.'); if (!d || d == s.npos) return false;
    auto e = L"*" + s.substr(d) + L";"; CharLowerBuffW(e.data(), (DWORD)e.size()); return e != L"*.pkg;" && (std::wstring(kTypes) + L";*.m4a;").find(e) != std::wstring::npos;
}

// Los de la galería no viajan: pesan y ya están en internet. Se apuntan y, al traer lo guardado, se descargan otra vez de allí con el nombre y los retoques que tenían.
struct Again { std::wstring from; std::vector<std::pair<const wchar_t*, std::wstring>> labels; bool on = false; };      // from: cuál es en la galería; on: era el que estaba puesto
static void Regain(std::vector<Again> want, bool loud); static std::map<std::wstring, Again> Regained;
static bool Labelled(const std::wstring& from, const std::wstring& id) { auto i = Regained.find(from); if (i == Regained.end()) return false; auto a = std::move(i->second); Regained.erase(i); for (auto& [sec, v] : a.labels) CfgPut(sec, id, v.c_str()); return a.on; }      // recién descargado: se le devuelve lo suyo. Verdadero si hay que ponerlo
static std::vector<Again> Away_(const std::wstring& ini, const std::set<std::wstring>& gone, bool on) {
    std::vector<Again> r; std::wstring use; if (on) for (auto& [k, v] : IniPart(L"fondo", ini)) if (!_wcsicmp(k.c_str(), L"actual")) use = v;
    for (auto& [from, id] : IniPart(L"galeria", ini)) { if (!CfgIn(L"galeria", from).empty() || gone.count(GoneKey(from, 0)) || std::any_of(r.begin(), r.end(), [&](auto& a) { return a.from == from; })) continue; Again a{from, {}, id == use}; for (auto sec : {L"nombres", L"favoritos", L"color", L"vida"}) for (auto& [k, v] : IniPart(sec, ini)) if (k == id) a.labels.push_back({sec, v}); r.push_back(std::move(a)); if (r.size() == 60) break; } return r;
}

// ---------- Guardar y traer ----------
static void Stepped(int v, void*) { Nb.part = v; }
static void Pulse() { SetTimer(P.wnd, 81, 400, [](HWND w, UINT, UINT_PTR id, DWORD) { if (Nb.halted && !P.busy && P.queue.empty()) { auto f = std::exchange(Nb.halted, nullptr); f(); } if (!Nb.busy) KillTimer(w, id); if (P.page == PAGE_GALLERY && G.view == G_ME) Repaint(); }); }      // el tanto por ciento, mientras se vea
static void Begin_(bool down) { Nb.busy = true; Nb.down = down; Nb.part = 0; Nb.why = {}; ResetEvent(Nb.stop); Pulse(); Repaint(); }
static void Rest_(const Fault& f) {      // cuándo volver a intentarlo solo. Lo que necesita a la persona espera a que abra el perfil
    bool net = f.code == "red" || f.code == "servidor" || f.code == "saturado" || f.code == "demasiados"; Nb.wait = GetTickCount64() + (!f ? 300000ull : net ? std::max(600000ull, f.wait * 1000ull) : 6 * 3600000ull); if (net || f.code == "archivo" || f.code == "version") Nb.due = true;
}
static void Save_(bool loud, bool sure, int again = 1); static void AskVault(std::function<void()> then = nullptr);
static void Fetch_(bool loud, bool settings, bool then) {      // baja lo guardado, lo junta con lo de aquí y, si hace falta, guarda el resultado
    if (Nb.busy) return; auto b = Baled(); auto loot = std::make_shared<VaultLoot>(); auto f = std::make_shared<Fault>(); auto dir = std::make_shared<std::wstring>(); auto got = std::make_shared<std::vector<std::string>>(); auto user = CloudUser(); Begin_(true);
    std::set<std::wstring> gone; if (!loud) for (auto& k : CfgKeys(L"quitados")) gone.insert(k);
    Away([=] {
        *f = VaultLoad(b->files, *loot, Stepped, nullptr, Nb.stop); if (*f || !loot->version) return; if (loot->dir.empty()) loot->dir = NewTemp(); *dir = loot->dir; if (dir->empty() || !CreateDirectoryW((*dir + L"fondos").c_str(), nullptr)) { *f = {"disco"}; return; }
        std::set<std::wstring> names; for (auto& v : loot->files) { if (v.here) { got->push_back(v.key); continue; } auto low = v.id; CharLowerBuffW(low.data(), (DWORD)low.size()); if (!SafeName(v.id) || gone.count(GoneKey(v.id, v.size)) || !names.insert(low).second) continue; if (MoveFileExW(v.file.c_str(), (*dir + L"fondos\\" + v.id).c_str(), 0)) got->push_back(v.key); }
        auto t = Wide(loot->text); if (!settings) for (size_t a = t.rfind(L"[fondo]", 0) == 0 ? 0 : t.find(L"\n[fondo]"); a != t.npos;) { if (a) a++; auto e = t.find(L"\n[", a); t.erase(a, e == t.npos ? t.npos : e + 1 - a); break; }      // «solo los fondos»: con sus nombres y listas, pero sin los ajustes
        t.insert(t.begin(), wchar_t(0xFEFF)); HANDLE h = CreateFileW((*dir + L"config.ini").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n = 0; bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, t.data(), DWORD(t.size() * 2), &n, nullptr) && n == t.size() * 2; if (h != INVALID_HANDLE_VALUE) CloseHandle(h); if (!ok) *f = {"disco"};
    }, [=] {
        if (*f || !loot->version || CloudUser() != user) { VaultDrop(*loot); Nb.busy = false; Nb.why = *f; Rest_(*f); if (loud && *f && f->code != "cancelado") Say(FaultSaid(*f)); Repaint(); return; }
        Nb.halted = [loot] { Nb.busy = false; Nb.wait = GetTickCount64() + 6 * 3600000ull; Away([loot] { VaultDrop(*loot); }, [] { Repaint(); }); };
        bool bare = Bare(); auto had = std::make_shared<std::set<std::wstring>>(); for (auto& i : P.items) had->insert(i.id);
        KeepJoin(*dir, [=](int, int lost) {
            int added = 0; for (auto& i : P.items) added += !had->count(i.id);      // fondos, no archivos: un vídeo son dos o tres
            auto apart = Away_(*dir + L"config.ini", gone, bare && settings); Nb.halted = nullptr; Nb.busy = false; if (lost) got->clear(); if (loud) { for (auto& v : loot->files) CfgPut(L"quitados", GoneKey(v.id, v.size), nullptr); for (auto& a : apart) CfgPut(L"quitados", GoneKey(a.from, 0), nullptr); }      // si alguno no se pudo copiar no se sabe cuál: todos siguen en la nube
            if (loud || added) Say(lost ? std::to_wstring(lost) + Tr(L" fondos no se han podido traer. Siguen guardados en tu cuenta.", L" wallpapers could not be brought. They are still saved in your account.") : added ? Tr(L"Fondos traídos de tu cuenta: ", L"Wallpapers brought from your account: ") + std::to_wstring(added) + L"." : Tr(L"Listo: los fondos guardados ya estaban todos aquí.", L"Done: every saved wallpaper was already here.")); if (!apart.empty()) Regain(apart, loud);
            Away([=] { *f = VaultKept(*loot, *got); VaultDrop(*loot); }, [=] { if (CloudUser() != user) return; Nb.why = *f; if (!*f && then) { if (apart.empty()) Save_(false, false, 0); else { Nb.due = true; Nb.wait = GetTickCount64() + 45000; AskVault(); } } Repaint(); });      // con descargas pendientes se guarda al acabar: si no, la copia se quedaría un rato sin ellas
        });
    });
}
static void Save_(bool loud, bool sure, int again) {
    if (Nb.busy) return; auto b = Baled(); auto f = std::make_shared<Fault>(); auto d = std::make_shared<VaultDone>(); auto v = std::make_shared<Vault>(); auto up = std::make_shared<bool>(false); auto user = CloudUser(); Nb.due = false; Begin_(false);
    Away([=] { *f = VaultSave(b->text, b->files, sure, *d, Stepped, nullptr, Nb.stop); *up = !VaultLook(*v); }, [=] {
        Nb.busy = false; if (CloudUser() != user) return; if (*up) { Nb.v = *v; Nb.look = N_OK; } Nb.why = *f; if (d->saved) { Nb.left = d->left; Nb.missing = d->missing; if (!*f || d->left) Nb.mark = b->mark; } Rest_(d->saved && f->code == "limite_nube" ? Fault{} : *f);
        if (f->code == "nube_apagada") { Away([user] { VaultForget(user, true); }, [] {}); Nb.v = {}; } if (f->code == "version" && *up && (v->joined || loud) && again) { Nb.why = {}; Fetch_(loud, true, true); return; }      // otro PC guardó después: se junta y se vuelve a guardar. Si aquí no se ha juntado nunca, antes se pregunta
        int was = _wtoi(CfgIn(L"nube", L"fuera").c_str()); if (d->saved && d->left != was) CfgPut(L"nube", L"fuera", d->left ? std::to_wstring(d->left).c_str() : nullptr);
        if (d->saved && d->left > (loud ? 0 : was)) Say(Tr(L"Tus ajustes están guardados, pero no caben ", L"Your settings are saved, but these don't fit: ") + std::to_wstring(d->left) + Tr(L" de tus fondos. En este PC siguen igual.", L" of your wallpapers. They are untouched on this PC.")); else if (*f && f->code != "cancelado" && (loud || f->code == "nube_menos")) Say(FaultSaid(*f)); else if (loud && !*f) Say(Tr(L"Guardado en tu cuenta.", L"Saved to your account.")); Repaint();
    });
}
static void AskVault(std::function<void()> then) {
    auto v = std::make_shared<Vault>(); auto f = std::make_shared<Fault>(); auto user = CloudUser(); Away([=] { *f = VaultLook(*v); }, [=] { if (CloudUser() != user) return; Nb.look = f->code == "nube_sin" ? N_NONE : *f ? N_BAD : N_OK; if (!*f) Nb.v = *v; Repaint(); if (!*f && then) then(); });
}
// Cada 15 segundos se mira si ha cambiado algo; se guarda cuando lleva un rato quieto y, como mucho, cada cinco minutos.
static void Tend() {
    auto now = GetTickCount64(); if (P.creator || P.page == PAGE_SETUP || Nb.busy || P.busy || P.press || Stuck() || !VaultMine()) return; if (auto s = Stamp_(); s != Nb.seen) { Nb.seen = s; Nb.stirred = now; Nb.due = true; return; }
    if (Nb.look == N_OK && (!Nb.v.on || !Nb.v.open || (Nb.v.version && !Nb.v.joined))) return; if (!Nb.due || now < Nb.wait || now - Nb.stirred < 12000) return; if (Nb.mark && Baled()->mark == Nb.mark) { Nb.due = false; return; } Save_(false, false);
}
static void TendSoon() { if (!P.creator) SetTimer(P.wnd, 80, 15000, [](HWND, UINT, UINT_PTR, DWORD) { Tend(); }); }

// ---------- En el perfil ----------
static void Bring_() {
    int a = Prompt(Tr(L"Traer lo guardado en tu cuenta", L"Bring what is saved in your account"), Tr(L"Se añaden los fondos que falten, con sus nombres, favoritos y listas. Lo que ya tienes en este PC no se borra.\n\n¿Traer también los ajustes? Los que ya hayas cambiado aquí se quedan como están.", L"Missing wallpapers are added, with their names, favourites and lists. Nothing on this PC is deleted.\n\nBring the settings too? The ones you already changed here stay as they are."), {Tr(L"Sí, todo", L"Yes, everything"), Tr(L"Solo los fondos", L"Wallpapers only"), Tr(L"Ahora no", L"Not now")}); if (a == 0 || a == 1) Fetch_(true, !a, true);
}
static void Offer() { AskVault([] { if (Nb.v.on && Nb.v.open && Nb.v.version && !Nb.v.joined && !Stuck() && !Ak.on && !P.creator) Bring_(); }); }      // recién entrado en un PC donde no se ha juntado nunca. «Ahora no» deja lo de la nube como está: no se guarda encima hasta que se traiga
static void StartCloud() {
    if (Prompt(Tr(L"Guardar en la nube", L"Save to the cloud"), Tr(L"Tus ajustes y los fondos que has añadido tú se guardan solos en tu cuenta, para tenerlos en otro PC o si reinstalas. Caben 50 MB.\n\nSe cifran en este PC: nadie más puede abrirlos, ni nosotros. Puedes apagarlo y borrarlo cuando quieras.\n\nPara abrirlos sin la contraseña hace falta un código de recuperación nuevo, que sustituye al que tenías.", L"Your settings and the wallpapers you added are saved to your account automatically, so you have them on another PC or after reinstalling. Up to 50 MB.\n\nThey are encrypted on this PC: nobody else can open them, not even us. You can turn it off and erase it at any time.\n\nOpening them without your password needs a new recovery code, which replaces the one you had."), {Tr(L"Encender", L"Turn on"), Tr(L"Ahora no", L"Not now")}) != 0) return;
    auto c = VaultCode(); if (c.empty()) { Say(FaultSaid({"servidor"})); return; } Zero(Turning); Turning = c; G.code = std::move(c); G.kept = false; G.fresh = false; Show_(G_CODE);
}
static std::wstring When_(long long at) { __time64_t t = at; tm a{}, b{}; __time64_t now = _time64(nullptr); if (!at || _localtime64_s(&a, &t) || _localtime64_s(&b, &now)) return L""; wchar_t s[40]; bool today = a.tm_yday == b.tm_yday && a.tm_year == b.tm_year; swprintf_s(s, today ? L"%s%02d:%02d" : L"%s%02d/%02d/%d", today ? Tr(L"hoy a las ", L"today at ") : L"", today ? a.tm_hour : Spanish() ? a.tm_mday : a.tm_mon + 1, today ? a.tm_min : Spanish() ? a.tm_mon + 1 : a.tm_mday, a.tm_year + 1900); return s; }
static std::wstring Megas(ULONGLONG b) { return std::to_wstring((b + (1 << 20) - 1) >> 20); }
static float CloudTall() { if (Nb.look == N_NONE || Nb.look == N_ASK) return 0; if (Nb.look == N_BAD || !Nb.v.on || !Nb.v.open || Nb.busy) return 108; return 164.f + (Nb.left || Nb.why.code == "nube_menos" ? 56 : 0) + (Nb.v.stale ? 56 : 0); }
static void CloudCard(Pen p) {
    auto& v = Nb.v; auto cloud = L"\xE753"; Text(Tr(L"Guardado en la nube", L"Saved to the cloud"), P.head, {p.x, p.y, p.x + p.w, p.y + 26}, C(kText)); p.y += 32;
    if (Nb.busy) { auto n = Nb.part ? L" " + std::to_wstring(Nb.part) + L" %" : std::wstring(); Line_(p, cloud, (Nb.down ? Tr(L"Trayendo tus fondos…", L"Bringing your wallpapers…") : Tr(L"Guardando…", L"Saving…")) + n, Tr(L"Puedes seguir usando el programa", L"You can keep using the app"), Tr(L"Parar", L"Stop"), [] { SetEvent(Nb.stop); }); return; }
    if (Nb.look == N_BAD) { Line_(p, cloud, Tr(L"No se puede mirar ahora", L"It can't be checked now"), Tr(L"El servidor no contesta. Lo de este PC sigue igual", L"The server is not answering. Nothing changed on this PC"), Tr(L"Reintentar", L"Try again"), [] { AskVault(); }); return; }
    if (!v.on) { Line_(p, cloud, Tr(L"Guardar mis fondos y ajustes", L"Save my wallpapers and settings"), Tr(L"Solos, cifrados y sin coste. Ahora está apagado", L"Automatic, encrypted and free. It is off now"), Tr(L"Encender", L"Turn on"), StartCloud); return; }
    if (!v.open) { Line_(p, L"\xE72E", Tr(L"Encendido, pero cerrado en este PC", L"On, but locked on this PC"), Tr(L"Escribe tu contraseña para abrir lo que guardas", L"Type your password to open what you keep"), Tr(L"Abrir", L"Open"), [] { OpenSure(S_VOPEN); }); return; }
    bool apart = v.version && !v.joined, bad = Nb.why && Nb.why.code != "cancelado" && Nb.why.code != "limite_nube" && Nb.why.code != "nube_menos"; auto size = Megas(v.bytes) + Tr(L" de ", L" of ") + Megas(v.most) + L" MB";
    if (apart) Line_(p, cloud, Tr(L"Hay una copia que no está en este PC", L"There is a copy that is not on this PC"), size + Tr(L". Hasta traerla no se guarda nada encima", L". Until you bring it, nothing is saved over it"), Tr(L"Traer", L"Bring"), Bring_);
    else Line_(p, cloud, bad ? Tr(L"Falta guardar lo último", L"The latest changes are not saved") : Nb.why.code == "nube_menos" ? Tr(L"En pausa hasta que decidas", L"Paused until you decide") : v.version ? Tr(L"Encendido: se guarda solo", L"On: saved automatically") : Tr(L"Encendido: aún no se ha guardado nada", L"On: nothing saved yet"), bad ? FaultSaid(Nb.why) : v.version ? Tr(L"Última vez, ", L"Last time, ") + When_(v.changed) + L" · " + size : Tr(L"Empieza solo dentro de un momento", L"It starts by itself in a moment"), Tr(L"Guardar ya", L"Save now"), [] { Save_(true, false); });
    if (Nb.why.code == "nube_menos") Line_(p, L"\xE7BA", Tr(L"Aquí faltan muchos de los fondos guardados", L"Many saved wallpapers are missing here"), Tr(L"Si los quitaste a propósito, deja solo los de este PC", L"If you removed them on purpose, keep only this PC's"), Tr(L"Decidir", L"Decide"), [] { int a = Prompt(Tr(L"Faltan fondos en este PC", L"Wallpapers missing on this PC"), Tr(L"Tu cuenta guarda fondos que este PC tenía y ya no tiene. Puedes traerlos otra vez o dejar en la nube solo los que hay aquí ahora.", L"Your account keeps wallpapers this PC had and no longer has. You can bring them back, or keep in the cloud only the ones here now."), {Tr(L"Traerlos", L"Bring them"), Tr(L"Dejar solo los de aquí", L"Keep only these"), Tr(L"Cancelar", L"Cancel")}); if (!a) Fetch_(true, false, true); else if (a == 1) Save_(true, true); });
    else if (Nb.left) Line_(p, L"\xE7BA", Tr(L"Fondos que no caben: ", L"Wallpapers that don't fit: ") + std::to_wstring(Nb.left), Nb.missing ? Tr(L"Faltan ", L"Short by ") + Megas(Nb.missing) + Tr(L" MB. En este PC siguen igual; los ajustes sí se guardan", L" MB. They are untouched here; settings are saved") : Tr(L"Son demasiados. En este PC siguen igual; los ajustes sí se guardan", L"There are too many. They are untouched here; settings are saved"), Tr(L"Ver mis fondos", L"See my wallpapers"), [] { GoPage(PAGE_HOME, -1); });
    if (v.stale) Line_(p, L"\xE777", Tr(L"Tu código de recuperación no abre la copia", L"Your recovery code doesn't open the copy"), Tr(L"Cambió desde una versión antigua. Crea otro", L"It was changed from an old version. Create another"), Tr(L"Crear otro", L"Create another"), [] { OpenSure(S_CODE); });
    Line_(p, L"\xE74D", Tr(L"Apagar y borrar lo guardado", L"Turn off and erase what is saved"), Tr(L"Lo de este PC sigue igual", L"Nothing changes on this PC"), Tr(L"Apagar", L"Turn off"), [] { OpenSure(S_VOFF); });
}

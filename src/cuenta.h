// La cuenta dentro de la ventana: entrar, crearla, recuperarla, el perfil y la verificación en dos pasos. La incluye galeria.h.
// Todo lo que pide al servidor pasa por comunidad.cpp. Las contraseñas se pintan con puntos, no se copian al portapapeles y se borran de la memoria al salir.
#include "qr.h"
enum { G_SHOP, G_IN, G_JOIN, G_LOST, G_CODE, G_ME, G_SURE, G_TWO, G_SPARE, G_MINE, G_EDIT, G_TALK, G_REPORT, G_QUEUE };
enum { S_PASS, S_TWO, S_OFF, S_SPARE, S_CODE, S_ERASE };      // para qué se pide la contraseña
static struct {
    int view = G_SHOP, back = G_SHOP, sure = 0, leak = 0; bool in = false, busy = false, agree = false, kept = false, need = false, fresh = false; float tall = 300; Me me; std::wstring error, code, secret, link, area;      // need: hace falta el código del móvil. fresh: la cuenta se acaba de crear
    size_t leakOf = 0; std::vector<std::wstring> spare, order; std::function<void()> submit, after; D2D1_RECT_F areaIn{};      // leak: 0 sin mirar, 1 mirando, 2 limpia, 3 filtrada. order: los cuadros de la pantalla, para el tabulador
} G;
static void LoadShop(); static bool Widen(); static std::wstring PickFile(int what); static void OpenMine(); static void OpenQueue(); static float Tags(float x, float y, float w, const wchar_t* tag);

// ---------- Lo que no debe quedar en la memoria ----------
struct Hush { std::wstring s; ~Hush() { if (!s.empty()) SecureZeroMemory(s.data(), s.size() * 2); } };
static std::shared_ptr<Hush> Hold(const wchar_t* key) { auto h = std::make_shared<Hush>(); h->s = P.field[key]; return h; }
static void Forget() {      // contraseñas y códigos escritos, también lo que se compuso para pintarlos
    for (auto& [k, t] : P.field) if (!k.rfind(L"#clave", 0) || k == L"#codigo" || k == L"#recupera") { if (!t.empty()) SecureZeroMemory(t.data(), t.size() * 2); t.clear(); }
    if (Secret(P.edit)) { if (!P.text.empty()) SecureZeroMemory(P.text.data(), P.text.size() * 2); P.text.clear(); P.edit.clear(); } Peek = false; G.leak = 0; G.leakOf = 0; Said.clear();
}
static void Zero(std::wstring& s) { if (!s.empty()) SecureZeroMemory(s.data(), s.size() * 2); s.clear(); }
static std::wstring QrOf; static std::unique_ptr<Qr> QrNow;      // el dibujo de la clave de los dos pasos, que también la contiene
static void Rinse() { Zero(G.code); Zero(G.secret); Zero(G.link); for (auto& s : G.spare) Zero(s); G.spare.clear(); Zero(QrOf); if (QrNow && !QrNow->dark.empty()) SecureZeroMemory(QrNow->dark.data(), QrNow->dark.size()); QrNow.reset(); }      // lo que el servidor solo enseña una vez
static bool SecretClip(const std::wstring& s) {      // se puede pegar, pero no queda en el historial del portapapeles ni viaja a otros equipos
    if (!OpenClipboard(P.wnd)) { Say(Tr(L"No se pudo copiar. Prueba otra vez.", L"It could not be copied. Try again.")); return false; } EmptyClipboard(); auto put = [](UINT kind, const void* data, size_t size) { HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, size); if (!g) return false; if (auto p = GlobalLock(g)) { memcpy(p, data, size); GlobalUnlock(g); if (SetClipboardData(kind, g)) return true; } GlobalFree(g); return false; };
    bool ok = true; DWORD no = 0; for (auto n : {L"ExcludeClipboardContentFromMonitorProcessing", L"CanIncludeInClipboardHistory", L"CanUploadToCloudClipboard"}) ok = put(RegisterClipboardFormatW(n), &no, sizeof no) && ok;      // antes que el texto y en la misma apertura: si no, Windows podría guardarlo en ese hueco
    ok = ok && put(CF_UNICODETEXT, s.c_str(), (s.size() + 1) * 2); CloseClipboard(); if (!ok) Say(Tr(L"No se pudo copiar. Prueba otra vez.", L"It could not be copied. Try again.")); return ok;
}
static std::wstring SavePlace(const std::wstring& name, const wchar_t* kind, const wchar_t* ext) {
    if (wchar_t t[512]; Trial() && GetEnvironmentVariableW(L"FONDO_CARPETA", t, 512)) return std::wstring(t) + L"\\" + name; Com<IFileSaveDialog> d; if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(d.put())))) return L"";
    auto all = L"*." + std::wstring(ext); COMDLG_FILTERSPEC f[] = {{kind, all.c_str()}}; d->SetFileTypes(1, f); d->SetDefaultExtension(ext); d->SetFileName(name.c_str()); Com<IShellItem> s; LPWSTR w; if (FAILED(d->Show(P.wnd)) || FAILED(d->GetResult(s.put())) || FAILED(s->GetDisplayName(SIGDN_FILESYSPATH, &w))) return L""; std::wstring r = w; CoTaskMemFree(w); return r;
}
static void SaveText(const std::wstring& name, const std::wstring& text) {
    auto to = SavePlace(name, Tr(L"Texto", L"Text"), L"txt"); if (to.empty()) return; auto t = "\xEF\xBB\xBF" + Utf8(text); HANDLE f = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); DWORD n = 0; bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, t.data(), (DWORD)t.size(), &n, nullptr) && n == t.size(); if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    SecureZeroMemory(t.data(), t.size()); Say(ok ? Tr(L"Guardado. No lo compartas con nadie.", L"Saved. Don't share it with anyone.") : Tr(L"No se pudo guardar ahí. Prueba en otra carpeta.", L"It could not be saved there. Try another folder."));
}

// ---------- Ir de una pantalla a otra ----------
static void Show_(int view) { EndEdit(true); G.view = view; G.error.clear(); G.order.clear(); G.submit = nullptr; P.scroll = 0; P.anim[L"desplaza"] = 0; P.anim[L"pagina"] = .35f; P.menu.clear(); P.keys = false; Repaint(); }
static bool Stuck() { return G.busy || ((G.view == G_CODE || G.view == G_SPARE) && !G.kept); }      // no se puede ir: se perdería un código que solo se enseña ahora
static void Leave_() { if (Stuck()) return; Forget(); Rinse(); G.after = nullptr; if (G.view != G_SHOP) { G.view = G_SHOP; G.error.clear(); G.order.clear(); } }      // al salir de la página
static bool StepBack() {      // la flecha, Escape y el botón lateral del ratón; falso si en la galería ya no queda nada que cerrar
    if (!P.share.empty()) { EndEdit(true); P.share.clear(); P.scroll = 0; Repaint(); return true; } if (G.view == G_SHOP) return Widen(); if (Stuck()) { if (!G.busy) Say(Tr(L"Guarda antes los códigos y marca la casilla.", L"Save the codes first and tick the box.")); return true; }
    int to = G.view == G_IN || G.view == G_REPORT ? G.back : G.view == G_JOIN || G.view == G_LOST ? G_IN : G.view == G_SURE || G.view == G_TWO ? G_ME : G.view == G_EDIT ? G_MINE : G_SHOP; if (G.view == G_IN) G.after = nullptr; Forget(); Rinse(); Show_(to); return true;
}
static void ToShop() { if (P.share.empty() && G.view == G_SHOP) return; if (Stuck()) { StepBack(); return; } EndEdit(true); P.share.clear(); Leave_(); Show_(G_SHOP); }      // un clic en «Galería» estando ya en ella
static bool MayGo() { return !Stuck() || G.busy || Prompt(Tr(L"Aún no has guardado el código", L"You haven't saved the code yet"), Tr(L"Solo se enseña ahora. Sin él no se puede recuperar la cuenta si pierdes la contraseña o el móvil.", L"It is only shown now. Without it the account can't be recovered if you lose your password or phone."), {Tr(L"Cerrar sin guardarlo", L"Close without saving it"), Tr(L"Volver y guardarlo", L"Go back and save it")}) == 0; }      // al cerrar la ventana
static void Write_(const std::wstring& key) { StartField(key); P.inBox = true; }      // y que soltar el ratón no lo cierre: el mismo cuadro puede estar en la pantalla de antes y en la de después
static void Error_(const std::wstring& s, const wchar_t* key = nullptr) { G.error = s; Announce(s); if (key) Write_(key); Repaint(); }
static void Ended() { G.in = false; G.me = {}; }
static void OpenIn() { if (G.view != G_IN && G.view != G_JOIN && G.view != G_LOST) G.back = G.view; G.need = false; Show_(G_IN); Write_(L"#usuario"); }
static void Need(std::function<void()> then) {      // lo que solo se puede hacer con cuenta: si no se ha entrado, se entra y se sigue por donde se iba
    if (CloudIn()) { then(); return; } Ended(); if (P.page != PAGE_GALLERY) GoPage(PAGE_GALLERY, -1); G.after = std::move(then); OpenIn(); Say(Tr(L"Para eso hace falta una cuenta. Es gratis y sin correo.", L"You need an account for that. It is free, no email required."));
}
static void Failed_(const Fault& f) { if (f.code == "sesion") { Ended(); if (P.page == PAGE_GALLERY && !Stuck()) OpenIn(); } Say(FaultSaid(f)); }
static void Ask_(std::function<Fault()> work, std::function<void()> done) {      // el botón principal de una pantalla: mientras contesta, no se puede pulsar otra vez
    if (G.busy) return; EndEdit(true); G.busy = true; G.error.clear(); auto f = std::make_shared<Fault>(); Repaint();
    Away([f, work] { *f = work(); }, [f, done] {
        G.busy = false; if (!*f) { done(); if (P.page != PAGE_GALLERY) Leave_(); return; } if (P.page != PAGE_GALLERY) { Say(FaultSaid(*f)); Leave_(); return; }
        if (f->code == "sesion") { Forget(); Failed_(*f); return; } if (f->code == "filtrada") G.leak = 3; bool first = f->code == "falta_codigo" && !G.need; if (first || f->code == "codigo") { G.need = true; P.field[L"#codigo"].clear(); } Error_(FaultSaid(*f), f->code == "falta_codigo" || f->code == "codigo" ? L"#codigo" : nullptr);
    });
}
static void Meet() { auto m = std::make_shared<Me>(); auto f = std::make_shared<Fault>(); Away([m, f] { *f = CloudStart(*m); }, [m, f] { G.in = CloudIn(); if (!*f) G.me = *m; else if (f->code == "sesion") { Ended(); Say(FaultSaid(*f)); } }); }      // si el servidor no contesta se sigue dentro: ya se verá
static void Entered() { G.in = true; G.me = {}; G.me.user = CloudUser(); Forget(); Meet(); LoadShop(); auto next = std::exchange(G.after, nullptr); Show_(next ? G.back : G_SHOP); if (next) next(); }

// ---------- Piezas ----------
struct Pen { float x, w, y; };
static void Para(Pen& p, const std::wstring& s, D2D1_COLOR_F c, float gap = 14) { float h = Tall(s, P.wrap, p.w); Text(s, P.wrap, {p.x, p.y, p.x + p.w, p.y + h + 4}, c); p.y += h + gap; }
static void Cue(Pen& p, const wchar_t* s) { Text(s, P.body, {p.x, p.y, p.x + p.w, p.y + 22}, C(kLabel)); p.y += 25; }
static void Entry(Pen& p, const wchar_t* key, const wchar_t* label, const wchar_t* hint, const wchar_t* icon) {
    Cue(p, label); bool dots = Secret(key); G.order.push_back(key); D2D1_RECT_F b{p.x, p.y, p.x + p.w - (dots ? 48 : 0), p.y + 42}; Field(key, hint, icon, b); Hear(b, label, LEFT); if (dots) Mini(Peek ? L"\xED1A" : L"\xE7B3", L"ojo", {b.right + 8, p.y + 1, p.x + p.w, p.y + 41}, true, [] { Peek = !Peek; if (!Peek) Said.clear(); P.inBox = true; }); p.y += 56;
}
static void Oops(Pen& p) {
    if (G.error.empty()) return; float h = Tall(G.error, P.wrap, p.w - 52) + 20; D2D1_RECT_F b{p.x, p.y, p.x + p.w, p.y + h}; Fill(b, 9, C(kRed, .14f)); Text(L"\xE783", P.iconS, {p.x + 12, p.y + h / 2 - 7, p.x + 32, p.y + h}, C(kRed), CENTER); Text(G.error, P.wrap, {p.x + 40, p.y + 10, p.x + p.w - 10, p.y + h}, C(kText)); p.y += h + 14;
}
static void Main(Pen& p, const wchar_t* icon, const wchar_t* label, std::function<void()> act) { G.submit = act; Button(G.busy ? L"\xE895" : icon, G.busy ? Tr(L"Un momento…", L"One moment…") : label, {p.x, p.y, p.x + p.w, p.y + 46}, true, [] { if (!G.busy && G.submit) { auto f = G.submit; f(); } }); p.y += 58; }
static void Tick(Pen& p, const wchar_t* key, const std::wstring& text, bool on, void (*flip)()) {
    float h = std::max(40.f, Tall(text, P.wrap, p.w - 62) + 20); D2D1_RECT_F c{p.x - 6, p.y, p.x + p.w + 6, p.y + h}; int i = AddHit(c, flip); if (P.hot == i) Fill(c, 9, C(0xFFFFFF, .05f)); Text(text, P.wrap, {p.x, p.y + 10, p.x + p.w - 56, p.y + h}, C(kText)); Toggle(key, on, p.x + p.w, p.y + h / 2); FocusRing(i, c, 9); p.y += h + 8;
}
static void Pair(Pen& p, const wchar_t* ia, const wchar_t* a, std::function<void()> fa, const wchar_t* ib, const wchar_t* b, std::function<void()> fb) { float h = (p.w - 10) / 2; Button(ia, a, {p.x, p.y, p.x + h, p.y + 40}, false, std::move(fa)); Button(ib, b, {p.x + h + 10, p.y, p.x + p.w, p.y + 40}, false, std::move(fb)); p.y += 52; }
static ID2D1Bitmap* FaceOf(const std::wstring& photo) { if (photo.empty()) return nullptr; auto k = L"foto:" + photo; if (auto p = P.pics.find(k); p != P.pics.end()) return p->second; Shared s; s.id = k; s.kind = L"foto"; s.photo = photo; Thumbs(s); return nullptr; }
static void Avatar(const std::wstring& photo, const std::wstring& name, float x, float y, float d, IDWriteTextFormat* f) {      // la foto en redondo, o la inicial
    D2D1_RECT_F b{x, y, x + d, y + d}; if (auto p = FaceOf(photo)) { Picture(p, b, b, d / 2); return; } FillAcc(b, d / 2, .8f); std::wstring n = name.substr(0, name.size() > 1 && IS_HIGH_SURROGATE(name[0]) ? 2 : 1); CharUpperBuffW(n.data(), (DWORD)n.size()); bool mute = P.ghost; P.ghost = true; float h = Tall(L"A", f, 100); Text(n, f, {x, y + (d - h) / 2, x + d, y + d}, C(kOn), CENTER); P.ghost = mute;
}
// El armazón de todas estas pantallas: flecha para volver, título y, debajo, lo que pinte cada una, que se desplaza si no cabe.
static void Leaf_(const wchar_t* title, const wchar_t* sub, float width, float slide, bool boxed, const std::function<void(Pen&)>& body) {
    float l = kNav + kPad, r = P.w - kPad, top = kTop + 78, bottom = P.h - 14; G.order.clear(); G.area.clear(); Mini(L"\xE72B", L"atras", {l, kTop + 12, l + 38, kTop + 50}, !Stuck(), [] { StepBack(); }); Header(l + 54, title, sub, P.busy ? r - 350 : r); if (P.busy) Progress(r);
    width = std::min(width, r - l); P.maxScroll = std::max(0.f, G.tall - (bottom - top) + 8); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); P.clipTop = top - 6; P.clipBottom = bottom; float x = (l + r - width) / 2, y = top - To(L"desplaza", P.scroll) + slide; size_t n = P.hits.size();
    P.rt->PushAxisAlignedClip({l - 10, top - 6, r + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); if (boxed) Box({x, y, x + width, y + G.tall - 6}); Pen p{boxed ? x + 28 : x, boxed ? width - 56 : width, boxed ? y + 24 : y}; body(p); float tall = p.y - y + (boxed ? 18 : 8); P.rt->PopAxisAlignedClip();
    if (std::abs(tall - G.tall) > .5f) { G.tall = tall; P.moving = true; } for (; n < P.hits.size(); n++) P.hits[n].scrolls = true;
}

// ---------- La contraseña ----------
static int Strength(const std::wstring& t) {      // 0 corta, 1 floja … 4 muy buena. Las letras repetidas o seguidas (aaaa, 1234) no cuentan
    if (t.size() < 8) return 0; int pool = 0, n = 0; bool a = false, b = false, c = false, d = false; for (size_t i = 0; i < t.size(); i++) { auto q = t[i]; if (iswdigit(q)) c = true; else if (iswupper(q)) b = true; else if (iswlower(q)) a = true; else d = true; if (!i || std::abs(int(q) - int(t[i - 1])) > 1) n++; }
    pool = a * 26 + b * 26 + c * 10 + d * 33; float bits = n * std::log2(float(pool)); return bits < 36 ? 1 : bits < 52 ? 2 : bits < 70 ? 3 : 4;
}
static const std::wstring& Typed(const wchar_t* key) { return P.edit == key ? P.text : P.field[key]; }
static void Meter(Pen& p, const wchar_t* key) {
    auto& t = Typed(key); size_t h = std::hash<std::wstring>()(t); if (h != G.leakOf) { G.leakOf = h; G.leak = 0; } if (!G.leak && P.edit != key && t.size() >= 8) { G.leak = 1; auto pass = Hold(key); auto bad = std::make_shared<bool>(false); Away([pass, bad] { *bad = PassLeaked(pass->s); }, [h, bad] { if (h == G.leakOf) G.leak = *bad ? 3 : 2; }); }      // se mira al salir del cuadro, no con cada letra
    int k = G.leak == 3 ? 1 : Strength(t); static const wchar_t* const said[] = {Tr(L"Al menos 8 caracteres", L"At least 8 characters"), Tr(L"Floja", L"Weak"), Tr(L"Aceptable", L"Fair"), Tr(L"Buena", L"Good"), Tr(L"Muy buena", L"Very good")}; std::wstring s = G.leak == 3 ? Tr(L"Está en listas de contraseñas robadas: elige otra", L"It is in lists of stolen passwords: choose another") : said[t.empty() ? 0 : k];
    float w = Width(s, P.small_) + 14, bw = std::max(20.f, (p.w - w - 12) / 4); for (int i = 0; i < 4; i++) { float x = p.x + i * (bw + 4); D2D1_RECT_F b{x, p.y - 5, x + bw, p.y - 1}; Fill(b, 2, C(0xFFFFFF, .12f)); if (i < k && !t.empty()) Fill(b, 2, k == 1 ? C(kRed) : k == 2 ? C(0xF2C14E) : C(kGreen)); } Text(s, P.small_, {p.x + p.w - w, p.y - 12, p.x + p.w, p.y + 8}, C(G.leak == 3 ? kRed : kDim), RIGHT); p.y += 16;
}
static bool PassFine(const wchar_t* key, const std::wstring& user) {
    auto& t = P.field[key]; if (t.size() < 8) { Error_(Tr(L"La contraseña necesita al menos 8 caracteres.", L"The password needs at least 8 characters."), key); return false; } auto low = t; CharLowerBuffW(low.data(), (DWORD)low.size()); bool same = !user.empty() && low == user; SecureZeroMemory(low.data(), low.size() * 2); if (same) { Error_(Tr(L"La contraseña no puede ser tu usuario.", L"The password can't be your user name."), key); return false; }
    if (G.leak == 3) { Error_(FaultSaid({"filtrada"}), key); return false; } return true;
}
static std::wstring UserTyped() { auto& u = P.field[L"#usuario"]; std::wstring r; for (auto c : u) if (c != L' ' && c != L'@') r += c; CharLowerBuffW(r.data(), (DWORD)r.size()); return u = r; }
static std::wstring CodeTyped() { std::wstring r; for (auto c : P.field[L"#codigo"]) if (c > 32) r += c; return r; }
static void CodeEntry(Pen& p) { Entry(p, L"#codigo", Tr(L"Código de verificación", L"Verification code"), Tr(L"Las 6 cifras de tu móvil, o un código de reserva", L"The 6 digits on your phone, or a backup code"), L"\xE8EA"); }

// ---------- Entrar, crear y recuperar ----------
static void DoIn() {
    EndEdit(true); auto user = UserTyped(); if (user.empty()) { Error_(Tr(L"Escribe tu usuario.", L"Type your user name."), L"#usuario"); return; } auto pass = Hold(L"#clave"); if (pass->s.empty()) { Error_(Tr(L"Escribe tu contraseña.", L"Type your password."), L"#clave"); return; }
    auto code = G.need ? CodeTyped() : L""; if (G.need && code.empty()) { Error_(FaultSaid({"falta_codigo"}), L"#codigo"); return; } Ask_([user, pass, code] { return CloudEnter(user, pass->s, code); }, [] { Entered(); Say(Tr(L"Ya has entrado.", L"You are signed in.")); });
}
static void OpenJoin() { G.agree = false; Show_(G_JOIN); Forget(); Write_(L"#usuario"); Away([] { CloudWarm(); }, [] {}); }
static void OpenLost() { G.need = false; Show_(G_LOST); Forget(); Write_(P.field[L"#usuario"].empty() ? L"#usuario" : L"#recupera"); }
static void InPage(float slide) {
    Leaf_(Tr(L"Entrar en tu cuenta", L"Sign in"), Tr(L"Solo hace falta para subir, votar y opinar. Ver y descargar es libre.", L"Only needed to upload, vote and review. Browsing and downloading are free."), 460, slide, true, [](Pen& p) {
        Entry(p, L"#usuario", Tr(L"Usuario", L"User name"), Tr(L"Tu usuario", L"Your user name"), L"\xE77B"); Entry(p, L"#clave", Tr(L"Contraseña", L"Password"), Tr(L"Tu contraseña", L"Your password"), L"\xE72E"); if (G.need) CodeEntry(p); Oops(p);
        Main(p, L"\xE8FA", Tr(L"Entrar", L"Sign in"), DoIn); Pair(p, L"\xE8FA", Tr(L"Crear una cuenta", L"Create an account"), OpenJoin, L"\xE897", Tr(L"No puedo entrar", L"I can't sign in"), OpenLost);
    });
}
static void DoJoin() {
    EndEdit(true); auto user = UserTyped(), name = P.field[L"#nombre"]; if (user.size() < 3 || user.size() > 20 || !(user[0] >= L'a' && user[0] <= L'z') || user.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789_") != user.npos) { Error_(FaultSaid({"datos", "usuario"}), L"#usuario"); return; }
    if (name.find_first_not_of(L' ') == name.npos) name = user; if (!PassFine(L"#clave", user)) return; if (!G.agree) { Error_(Tr(L"Para crear la cuenta hay que tener 14 años o más y aceptar la privacidad y las normas.", L"To create an account you must be 14 or older and accept the privacy text and the rules.")); return; }
    auto pass = Hold(L"#clave"); auto fresh = std::make_shared<std::wstring>(); bool sure = G.leak == 2; Ask_([user, name, pass, fresh, sure] { return !sure && PassLeaked(pass->s) ? Fault{"filtrada"} : CloudJoin(user, name, pass->s, *fresh, nullptr); }, [fresh] { G.in = true; Forget(); G.code = std::move(*fresh); G.kept = false; G.fresh = true; Show_(G_CODE); });
}
static void JoinPage(float slide) {
    Leaf_(Tr(L"Crear una cuenta", L"Create an account"), Tr(L"Gratis, sin correo y sin teléfono", L"Free, with no email and no phone"), 480, slide, true, [](Pen& p) {
        Entry(p, L"#usuario", Tr(L"Usuario, para entrar", L"User name, to sign in"), Tr(L"Letras minúsculas, números o _", L"Lowercase letters, numbers or _"), L"\xE77B"); Entry(p, L"#nombre", Tr(L"Nombre, el que verán los demás", L"Name, the one others will see"), Tr(L"El que quieras; se puede cambiar", L"Any you like; you can change it"), L"\xE8D4"); Entry(p, L"#clave", Tr(L"Contraseña", L"Password"), Tr(L"Mínimo 8 caracteres", L"At least 8 characters"), L"\xE72E"); Meter(p, L"#clave");
        Button(L"\xE8A7", Tr(L"Leer la privacidad y las normas", L"Read the privacy text and the rules"), {p.x, p.y, p.x + p.w, p.y + 38}, false, [] { Go(RulesPage()); }); p.y += 46; Tick(p, L"acepto", Tr(L"Tengo 14 años o más y acepto la privacidad y las normas", L"I am 14 or older and accept the privacy text and the rules"), G.agree, [] { G.agree = !G.agree; G.error.clear(); });
        Oops(p); Main(p, L"\xE8FA", Tr(L"Crear la cuenta", L"Create the account"), DoJoin); Para(p, Tr(L"La contraseña no sale de este PC: al servidor solo llega una huella que no se puede leer.", L"Your password never leaves this PC: the server only gets a fingerprint that can't be read."), C(kDim), 8);
    });
}
static void DoLost() {
    EndEdit(true); auto user = UserTyped(); auto code = Hold(L"#recupera"), pass = Hold(L"#clave"); if (user.empty()) { Error_(Tr(L"Escribe tu usuario.", L"Type your user name."), L"#usuario"); return; } if (code->s.size() < 10) { Error_(Tr(L"Escribe el código de recuperación que guardaste al crear la cuenta.", L"Type the recovery code you saved when you created the account."), L"#recupera"); return; } if (!PassFine(L"#clave", user)) return;
    CharUpperBuffW(code->s.data(), (DWORD)code->s.size()); auto two = G.need ? CodeTyped() : L""; auto fresh = std::make_shared<std::wstring>(); bool sure = G.leak == 2; Ask_([=] { return !sure && PassLeaked(pass->s) ? Fault{"filtrada"} : CloudRecover(user, code->s, pass->s, two, *fresh); }, [fresh] { G.in = true; Forget(); G.code = std::move(*fresh); G.kept = false; G.fresh = false; Show_(G_CODE); });
}
static void LostPage(float slide) {
    Leaf_(Tr(L"Recuperar tu cuenta", L"Recover your account"), Tr(L"Con el código de recuperación eliges una contraseña nueva", L"With the recovery code you choose a new password"), 480, slide, true, [](Pen& p) {
        Entry(p, L"#usuario", Tr(L"Usuario", L"User name"), Tr(L"Tu usuario", L"Your user name"), L"\xE77B"); Entry(p, L"#recupera", Tr(L"Código de recuperación", L"Recovery code"), L"XXXXX-XXXXX-XXXXX-XXXXX-XXXXX", L"\xE8D7"); Entry(p, L"#clave", Tr(L"Contraseña nueva", L"New password"), Tr(L"Mínimo 8 caracteres", L"At least 8 characters"), L"\xE72E"); Meter(p, L"#clave"); if (G.need) CodeEntry(p); Oops(p);
        Main(p, L"\xE72C", Tr(L"Cambiar la contraseña y entrar", L"Change the password and sign in"), DoLost); Para(p, Tr(L"Es el que guardaste al crear la cuenta. Como no pedimos tu correo, sin él no podemos devolverte la cuenta.", L"It is the one you saved when you created the account. We never ask for your email, so without it we can't give the account back."), C(kDim), 8);
    });
}
static void CodeBox(Pen& p, const std::wstring& s) { float h = 62; D2D1_RECT_F b{p.x, p.y, p.x + p.w, p.y + h}; Fill(b, 10, C(0x000000, .3f)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 10, C(kAcc, .7f), 1); bool big = Width(s, P.title) < p.w - 24; Text(s, big ? P.title : P.head, {b.left, b.top + (big ? 14 : 20), b.right, b.bottom}, C(kText), CENTER); p.y += h + 12; }
static std::wstring CodeHead() { return std::wstring(L"Light Wallpapers\r\n") + Tr(L"Usuario: ", L"User name: ") + CloudUser() + L"\r\n"; }
static void CodePage(float slide) {
    Leaf_(Tr(L"Guarda este código", L"Save this code"), Tr(L"Es la única forma de recuperar la cuenta si olvidas la contraseña", L"It is the only way to recover the account if you forget the password"), 560, slide, true, [](Pen& p) {
        Para(p, Tr(L"Solo se enseña ahora. Guárdalo fuera de este PC: en el móvil, en un gestor de contraseñas o en un papel. Quien lo tenga puede entrar en tu cuenta.", L"It is only shown now. Keep it away from this PC: on your phone, in a password manager or on paper. Anyone who has it can get into your account."), C(kText, .85f)); CodeBox(p, G.code);
        Pair(p, L"\xE8C8", Tr(L"Copiar", L"Copy"), [] { if (SecretClip(G.code)) Say(Tr(L"Copiado. Pégalo donde lo vayas a guardar.", L"Copied. Paste it where you will keep it.")); }, L"\xE74E", Tr(L"Guardar en un archivo", L"Save to a file"), [] { SaveText(Tr(L"Código de recuperación.txt", L"Recovery code.txt"), CodeHead() + Tr(L"Código de recuperación: ", L"Recovery code: ") + G.code + L"\r\n"); });
        Tick(p, L"guardado", Tr(L"Ya lo he guardado en un sitio seguro", L"I have saved it somewhere safe"), G.kept, [] { G.kept = !G.kept; G.error.clear(); }); Oops(p);
        Main(p, L"\xE73E", Tr(L"Seguir", L"Continue"), [] { if (!G.kept) { Error_(Tr(L"Marca la casilla cuando lo hayas guardado.", L"Tick the box once you have saved it.")); return; } Rinse(); bool fresh = std::exchange(G.fresh, false); if (G.me.user.empty()) { Entered(); if (fresh) Say(Tr(L"¡Cuenta lista! En tu perfil puedes poner una foto y activar la verificación en dos pasos.", L"Account ready! In your profile you can add a photo and turn on two-step verification.")); } else Show_(G_ME); });
    });
}

// ---------- El perfil ----------
static void OpenMe() { Need([] { Show_(G_ME); P.field[L"#nombre"] = G.me.name; Meet(); }); }
static void OpenSure(int what) { G.sure = what; G.need = G.me.two && what != S_TWO; Show_(G_SURE); Forget(); Write_(what == S_PASS ? L"#clave.ahora" : L"#clave"); }
static void Line_(Pen& p, const wchar_t* icon, const std::wstring& title, const std::wstring& sub, const wchar_t* button, std::function<void()> act) {
    float bw = Width(button, P.mid) + 36; D2D1_RECT_F b{p.x + p.w - bw, p.y + 9, p.x + p.w, p.y + 45}; Text(icon, P.icon, {p.x, p.y + 17, p.x + 26, p.y + 44}, C(kLabel), CENTER); Text(title, P.mid, {p.x + 40, p.y + 7, b.left - 12, p.y + 28}, C(kText)); Text(sub, P.wrap, {p.x + 40, p.y + 28, b.left - 12, p.y + 48}, C(kDim));
    int i = AddHit(b, std::move(act)); Fill(b, 9, C(0xFFFFFF, .075f + .075f * To(L"fila" + title, P.hot == i ? 1.f : 0.f))); Text(button, P.mid, {b.left, b.top + 8, b.right, b.bottom}, C(kText), CENTER); Hear(b, title, LEFT); FocusRing(i, b, 9); p.y += 56;
}
static void SetFace(const std::wstring& file) { Ask_([file] { return CloudFace(file); }, [file] { Meet(); Say(file.empty() ? Tr(L"Foto quitada.", L"Photo removed.") : Tr(L"Foto cambiada.", L"Photo changed.")); }); }
static void SetName() { EndEdit(true); auto n = P.field[L"#nombre"]; if (n == G.me.name) return; Ask_([n] { return CloudName(n); }, [] { Meet(); Say(Tr(L"Nombre cambiado.", L"Name changed.")); LoadShop(); }); }
static void SignOut(bool all) { if (all && Prompt(Tr(L"Cerrar todas las sesiones", L"Close every session"), Tr(L"Se saldrá de tu cuenta en este PC y en cualquier otro donde la tengas abierta.", L"Your account will be signed out on this PC and on any other where it is open."), {Tr(L"Cerrar todas", L"Close all"), Tr(L"Cancelar", L"Cancel")}) != 0) return; Ask_([all] { return CloudLeave(all); }, [] { Ended(); Forget(); Show_(G_SHOP); Say(Tr(L"Sesión cerrada.", L"Signed out.")); LoadShop(); }); }
static void Export_() { auto to = SavePlace(Tr(L"Mis datos de Light Wallpapers.json", L"My Light Wallpapers data.json"), Tr(L"Datos", L"Data"), L"json"); if (!to.empty()) Ask_([to] { return CloudExport(to); }, [] { Say(Tr(L"Guardado: ahí está todo lo que tenemos de tu cuenta.", L"Saved: that is everything we hold about your account.")); }); }
static void MePage(float slide) {
    Leaf_(Tr(L"Mi perfil", L"My profile"), Tr(L"Lo que ven los demás y la seguridad de tu cuenta", L"What others see, and your account's security"), 720, slide, false, [](Pen& q) {
        auto& m = G.me; auto card = [&](float h) { Box({q.x, q.y, q.x + q.w, q.y + h}); Pen p{q.x + 24, q.w - 48, q.y + 18}; q.y += h + 14; return p; }; if (!G.error.empty()) Oops(q);
        { Pen p = card(150); Avatar(m.photo, m.name.empty() ? m.user : m.name, p.x, p.y, 112, P.title); float x = p.x + 136; Pen n{x, p.w - 136 - 120, p.y}; Entry(n, L"#nombre", Tr(L"Nombre, el que ven los demás", L"Name, the one others see"), Tr(L"Tu nombre", L"Your name"), nullptr); G.submit = SetName; Button(L"\xE74E", Tr(L"Guardar", L"Save"), {p.x + p.w - 110, p.y + 25, p.x + p.w, p.y + 67}, false, SetName);
          float y = p.y + 78; auto a = Tr(m.photo.empty() ? L"Poner una foto" : L"Cambiar la foto", m.photo.empty() ? L"Add a photo" : L"Change the photo"); float w = Width(a, P.mid) + 60; Button(L"\xE722", a, {x, y, x + w, y + 36}, false, [] { if (auto f = PickFile(1); !f.empty()) SetFace(f); }); if (!m.photo.empty()) Button(L"\xE74D", Tr(L"Quitarla", L"Remove it"), {x + w + 10, y, x + w + 130, y + 36}, false, [] { SetFace(L""); }); Text(L"@" + m.user, P.body, {x + w + 144, y + 7, p.x + p.w, y + 30}, C(kDim), RIGHT); }
        { Pen p = card(m.two ? 332.f : 276.f); Text(Tr(L"Seguridad", L"Security"), P.head, {p.x, p.y, p.x + p.w, p.y + 26}, C(kText)); p.y += 32; Line_(p, L"\xE72E", Tr(L"Contraseña", L"Password"), Tr(L"Al cambiarla se cierran las demás sesiones", L"Changing it closes the other sessions"), Tr(L"Cambiar", L"Change"), [] { OpenSure(S_PASS); });
          Line_(p, L"\xE8EA", Tr(L"Verificación en dos pasos", L"Two-step verification"), m.two ? Tr(L"Activada: para entrar hace falta tu móvil", L"On: signing in needs your phone") : Tr(L"Recomendada: aunque alguien sepa tu contraseña, no podrá entrar", L"Recommended: even with your password, nobody else gets in"), m.two ? Tr(L"Quitar", L"Turn off") : Tr(L"Activar", L"Turn on"), [two = m.two] { OpenSure(two ? S_OFF : S_TWO); });
          if (m.two) Line_(p, L"\xE8D7", Tr(L"Códigos de reserva", L"Backup codes"), Tr(L"Por si pierdes el móvil. Te quedan ", L"In case you lose your phone. Left: ") + std::to_wstring(m.spare), Tr(L"Crear otros", L"Create new ones"), [] { OpenSure(S_SPARE); }); Line_(p, L"\xE777", Tr(L"Código de recuperación", L"Recovery code"), Tr(L"Si has perdido el tuyo, crea otro: el anterior deja de valer", L"If you lost yours, create another: the old one stops working"), Tr(L"Crear otro", L"Create another"), [] { OpenSure(S_CODE); }); Line_(p, L"\xE7E8", Tr(L"Sesiones abiertas", L"Open sessions"), Tr(L"Sale de tu cuenta en todos los equipos", L"Signs your account out everywhere"), Tr(L"Cerrar todas", L"Close all"), [] { SignOut(true); }); }
        { Pen p = card(220); Text(Tr(L"Tus datos", L"Your data"), P.head, {p.x, p.y, p.x + p.w, p.y + 26}, C(kText)); p.y += 32; Line_(p, L"\xE896", Tr(L"Descargar mis datos", L"Download my data"), Tr(L"Un archivo con todo lo que se guarda de ti", L"A file with everything that is stored about you"), Tr(L"Descargar", L"Download"), Export_); Line_(p, L"\xE8A7", Tr(L"Privacidad y normas", L"Privacy and rules"), Tr(L"Qué se guarda, para qué y qué se puede subir", L"What is stored, what for, and what can be uploaded"), Tr(L"Leer", L"Read"), [] { Go(RulesPage()); }); Line_(p, L"\xE74D", Tr(L"Eliminar la cuenta", L"Delete the account"), Tr(L"Se borran también tus fondos, votos y reseñas", L"Your wallpapers, votes and reviews are deleted too"), Tr(L"Eliminar", L"Delete"), [] { OpenSure(S_ERASE); }); }
    });
}
static void DoSure() {
    EndEdit(true); int what = G.sure; auto pass = Hold(what == S_PASS ? L"#clave.ahora" : L"#clave"), next = Hold(L"#clave"); auto code = G.need ? CodeTyped() : L""; if (pass->s.empty()) { Error_(Tr(L"Escribe tu contraseña.", L"Type your password."), what == S_PASS ? L"#clave.ahora" : L"#clave"); return; }
    if (what == S_PASS) { if (!PassFine(L"#clave", G.me.user)) return; if (pass->s == next->s) { Error_(Tr(L"La contraseña nueva es igual que la de ahora.", L"The new password is the same as the current one."), L"#clave"); return; } } if (G.need && code.empty()) { Error_(FaultSaid({"falta_codigo"}), L"#codigo"); return; }
    if (what == S_ERASE && Prompt(Tr(L"Eliminar la cuenta", L"Delete the account"), Tr(L"Se borran para siempre tu cuenta, tus fondos publicados, tus votos y tus reseñas. No se puede deshacer.", L"Your account, your published wallpapers, your votes and your reviews are deleted for good. This can't be undone."), {Tr(L"Eliminar", L"Delete"), Tr(L"Cancelar", L"Cancel")}) != 0) return;
    auto a = std::make_shared<std::wstring>(), b = std::make_shared<std::wstring>(); auto list = std::make_shared<std::vector<std::wstring>>(); bool sure = G.leak == 2;
    Ask_([=]() -> Fault { switch (what) { case S_PASS: return !sure && PassLeaked(next->s) ? Fault{"filtrada"} : CloudPass(pass->s, next->s, code); case S_TWO: return CloudTwoStart(pass->s, *a, *b); case S_OFF: return CloudTwoOff(pass->s, code); case S_SPARE: return CloudTwoSpare(pass->s, code, *list); case S_CODE: return CloudFreshCode(pass->s, code, *a); } return CloudErase(pass->s, code); },
        [=] { Forget(); G.need = false; switch (what) { case S_PASS: Show_(G_ME); Say(Tr(L"Contraseña cambiada.", L"Password changed.")); break; case S_TWO: G.secret = std::move(*a); G.link = std::move(*b); Show_(G_TWO); Write_(L"#codigo"); break; case S_OFF: Meet(); Show_(G_ME); Say(Tr(L"Verificación en dos pasos quitada.", L"Two-step verification is off.")); break; case S_SPARE: G.spare = std::move(*list); G.kept = false; Show_(G_SPARE); break; case S_CODE: G.code = std::move(*a); G.kept = false; G.fresh = false; Show_(G_CODE); break; default: Ended(); Show_(G_SHOP); Say(Tr(L"Cuenta eliminada. Ya no queda nada tuyo en el servidor.", L"Account deleted. Nothing of yours is left on the server.")); LoadShop(); } });
}
static void SurePage(float slide) {
    static const wchar_t* const t[][4] = {{L"Cambiar la contraseña", L"Change the password", L"Cambiarla", L"Change it"}, {L"Activar la verificación en dos pasos", L"Turn on two-step verification", L"Seguir", L"Continue"}, {L"Quitar la verificación en dos pasos", L"Turn off two-step verification", L"Quitarla", L"Turn it off"}, {L"Crear códigos de reserva nuevos", L"Create new backup codes", L"Crearlos", L"Create them"}, {L"Crear otro código de recuperación", L"Create another recovery code", L"Crearlo", L"Create it"}, {L"Eliminar la cuenta", L"Delete the account", L"Eliminar la cuenta", L"Delete the account"}}; auto& k = t[G.sure];
    Leaf_(Tr(k[0], k[1]), Tr(L"Antes, confirma que eres tú", L"First, confirm it is you"), 460, slide, true, [&k](Pen& p) {
        if (G.sure == S_PASS) { Entry(p, L"#clave.ahora", Tr(L"Contraseña de ahora", L"Current password"), Tr(L"La que usas ahora", L"The one you use now"), L"\xE72E"); Entry(p, L"#clave", Tr(L"Contraseña nueva", L"New password"), Tr(L"Mínimo 8 caracteres", L"At least 8 characters"), L"\xE72E"); Meter(p, L"#clave"); } else Entry(p, L"#clave", Tr(L"Contraseña", L"Password"), Tr(L"Tu contraseña", L"Your password"), L"\xE72E");
        if (G.need) CodeEntry(p); Oops(p); Main(p, G.sure == S_ERASE ? L"\xE74D" : L"\xE73E", Tr(k[2], k[3]), DoSure);
    });
}
static void TwoPage(float slide) {
    Leaf_(Tr(L"Activar la verificación en dos pasos", L"Turn on two-step verification"), Tr(L"Para entrar hará falta también un código de tu móvil", L"Signing in will also need a code from your phone"), 640, slide, true, [](Pen& p) {
        auto& qr = QrNow; if (QrOf != G.link) { QrOf = G.link; auto t = Utf8(G.link); qr = std::make_unique<Qr>(t); SecureZeroMemory(t.data(), t.size()); } float side = 212; D2D1_RECT_F b{p.x, p.y, p.x + side, p.y + side}; P.br->SetColor(Raw(0xFFFFFF)); P.rt->FillRoundedRectangle({b, 10, 10}, P.br); if (qr && qr->size) { float m = side / (qr->size + 8); auto was = P.rt->GetAntialiasMode(); P.rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED); P.br->SetColor(Raw(0)); for (int y = 0; y < qr->size; y++) for (int x = 0; x < qr->size; x++) if (qr->At(x, y)) P.rt->FillRectangle({b.left + (x + 4) * m, b.top + (y + 4) * m, b.left + (x + 5) * m, b.top + (y + 5) * m}, P.br); P.rt->SetAntialiasMode(was); } Hear(b, Tr(L"Código QR con tu clave", L"QR code with your key"), LEFT);
        Pen s{p.x + side + 24, p.w - side - 24, p.y}; Para(s, Tr(L"1. Abre en el móvil una aplicación de verificación: Google Authenticator, Microsoft Authenticator, Aegis… Son gratis.", L"1. Open an authenticator app on your phone: Google Authenticator, Microsoft Authenticator, Aegis… They are free."), C(kText, .88f), 10); Para(s, Tr(L"2. Añade una cuenta y apunta la cámara al cuadro. Si no puedes, escribe allí esta clave:", L"2. Add an account and point the camera at the square. If you can't, type this key there:"), C(kText, .88f), 8);
        std::wstring four; for (size_t i = 0; i < G.secret.size(); i++) { if (i && i % 4 == 0) four += L' '; four += G.secret[i]; } Para(s, four, C(kGlow), 8); Button(L"\xE8C8", Tr(L"Copiar la clave", L"Copy the key"), {s.x, s.y, s.x + s.w, s.y + 36}, false, [] { if (SecretClip(G.secret)) Say(Tr(L"Clave copiada.", L"Key copied.")); }); s.y += 46; p.y = std::max(p.y + side, s.y) + 16;
        Entry(p, L"#codigo", Tr(L"3. Escribe el código que sale en el móvil", L"3. Type the code shown on your phone"), Tr(L"6 cifras", L"6 digits"), L"\xE8EA"); Oops(p); Main(p, L"\xE73E", Tr(L"Activar", L"Turn on"), [] { EndEdit(true); auto c = CodeTyped(); if (c.size() != 6) { Error_(Tr(L"Son 6 cifras.", L"It is 6 digits."), L"#codigo"); return; } auto l = std::make_shared<std::vector<std::wstring>>(); Ask_([c, l] { return CloudTwoOn(c, *l); }, [l] { Forget(); Rinse(); G.spare = std::move(*l); G.kept = false; Meet(); Show_(G_SPARE); Say(Tr(L"Verificación en dos pasos activada.", L"Two-step verification is on.")); }); });
    });
}
static void SparePage(float slide) {
    Leaf_(Tr(L"Guarda tus códigos de reserva", L"Save your backup codes"), Tr(L"Cada uno sirve una vez, para entrar si pierdes el móvil", L"Each works once, to sign in if you lose your phone"), 560, slide, true, [](Pen& p) {
        int n = (int)G.spare.size(); float h = (n + 1) / 2 * 30.f + 24; Fill({p.x, p.y, p.x + p.w, p.y + h}, 10, C(0x000000, .3f)); for (int k = 0; k < n; k++) Text(G.spare[k], P.head, {p.x + k % 2 * p.w / 2, p.y + 14 + k / 2 * 30, p.x + (k % 2 + 1) * p.w / 2, p.y + 40 + k / 2 * 30}, C(kText), CENTER); p.y += h + 14; auto all = [] { std::wstring r; for (auto& s : G.spare) r += s + L"\r\n"; return r; };
        Pair(p, L"\xE8C8", Tr(L"Copiar", L"Copy"), [all] { if (SecretClip(all())) Say(Tr(L"Copiados.", L"Copied.")); }, L"\xE74E", Tr(L"Guardar en un archivo", L"Save to a file"), [all] { SaveText(Tr(L"Códigos de reserva.txt", L"Backup codes.txt"), CodeHead() + Tr(L"Códigos de reserva, de un solo uso:", L"Backup codes, one use each:") + L"\r\n" + all()); });
        Tick(p, L"guardado", Tr(L"Ya los he guardado en un sitio seguro", L"I have saved them somewhere safe"), G.kept, [] { G.kept = !G.kept; G.error.clear(); }); Oops(p); Main(p, L"\xE73E", Tr(L"Hecho", L"Done"), [] { if (!G.kept) { Error_(Tr(L"Marca la casilla cuando los hayas guardado.", L"Tick the box once you have saved them.")); return; } Rinse(); Meet(); Show_(G_ME); });
    });
}

// ---------- El teclado en los cuadros ----------
static size_t AccountRoom() { auto& k = P.edit; return Secret(k) ? 128 : k == L"#resena" || k == L"#denuncia" ? 500 : k == L"#nombre" ? 40 : k == L"#usuario" ? 21 : k == L"#codigo" ? 24 : k == L"#recupera" ? 40 : 0; }      // 0: lo de siempre
static bool AccountKey(WPARAM k) {      // verdadero si era para una de estas pantallas
    auto& o = G.order; auto at = std::find(o.begin(), o.end(), P.edit); if (P.page != PAGE_GALLERY || at == o.end()) return false; bool shift = GetKeyState(VK_SHIFT) < 0;
    if (k == VK_TAB) { auto i = at - o.begin() + (shift ? -1 : 1); if (i >= 0 && i < (ptrdiff_t)o.size()) { auto next = o[size_t(i)]; StartField(next); return true; } for (int n = 0; n < (int)P.hits.size(); n++) if (P.hits[n].write == P.edit) { P.focus = std::clamp(n + (shift ? -1 : 1), 0, (int)P.hits.size() - 1); P.keys = true; } EndEdit(true); return true; }
    if (k == VK_RETURN && G.submit) { EndEdit(true); auto f = G.submit; f(); return true; } if (k == VK_ESCAPE) { EndEdit(true); return true; }
    if (P.edit == G.area && (k == VK_UP || k == VK_DOWN)) { Com<IDWriteTextLayout> l; P.wrap->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); P.dw->CreateTextLayout(P.text.c_str(), (UINT32)P.text.size(), P.wrap, G.areaIn.right - G.areaIn.left, 2000, l.put()); float x, y; BOOL tail, in; DWRITE_HIT_TEST_METRICS m; if (!l) return true; l->HitTestTextPosition((UINT32)P.caret, FALSE, &x, &y, &m); l->HitTestPoint(x, y + (k == VK_UP ? -.5f : 1.5f) * m.height, &tail, &in, &m); P.all = false; P.mark = size_t(-1); P.caret = std::min(P.text.size(), size_t(m.textPosition + (tail ? m.length : 0))); Repaint(); return true; }
    return false;
}
static void Area(Pen& p, const wchar_t* key, const wchar_t* label, const wchar_t* hint, float h) {      // un cuadro de varias líneas
    Cue(p, label); G.order.push_back(key); D2D1_RECT_F b{p.x, p.y, p.x + p.w, p.y + h}, in{b.left + 12, b.top + 9, b.right - 12, b.bottom - 6}; bool on = P.edit == key; std::wstring k = key; G.area = key; G.areaIn = in; auto& t = on ? P.text : P.field[key]; Com<IDWriteTextLayout> l; P.wrap->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); P.dw->CreateTextLayout(t.c_str(), (UINT32)t.size(), P.wrap, in.right - in.left, 2000, l.put());
    int i = AddHit(b, [k, in] { StartField(k); P.inBox = true; if (P.keys) return; Com<IDWriteTextLayout> l; P.wrap->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); P.dw->CreateTextLayout(P.text.c_str(), (UINT32)P.text.size(), P.wrap, in.right - in.left, 2000, l.put()); BOOL tail = FALSE, inside = FALSE; DWRITE_HIT_TEST_METRICS m{}; if (l) l->HitTestPoint(P.mouse.x - in.left, P.mouse.y - in.top, &tail, &inside, &m); P.all = false; P.mark = size_t(-1); P.caret = std::min(P.text.size(), size_t(m.textPosition + (tail ? m.length : 0))); }, true, [k] { TextMenu(k); });
    Fill(b, 9, C(0x000000, .28f)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 9, on ? C(kAcc) : C(0xFFFFFF, .10f + .10f * To(L"campo" + k, P.hot == i ? 1.f : 0.f)), on ? 1.6f : 1); Hear(b, label, LEFT); if (t.empty()) Text(hint, P.wrap, {in.left + (on ? 4 : 0), in.top, in.right, in.bottom}, C(kDim, .8f)); else Hear(b, t, LEFT);
    if (l) { if (on) { auto [a, z] = Span(); if (a != z) { UINT32 n = 0; DWRITE_HIT_TEST_METRICS m[16]; if (SUCCEEDED(l->HitTestTextRange((UINT32)a, UINT32(z - a), in.left, in.top, m, 16, &n))) for (UINT32 q = 0; q < n; q++) Fill({m[q].left, m[q].top, m[q].left + m[q].width, m[q].top + m[q].height}, 2, C(kAcc, .6f)); } } P.br->SetColor(C(kText)); P.rt->DrawTextLayout({in.left, in.top}, l, P.br, D2D1_DRAW_TEXT_OPTIONS_NONE); if (on && !P.all) { float x = 0, y = 0; DWRITE_HIT_TEST_METRICS m; l->HitTestTextPosition((UINT32)P.caret, FALSE, &x, &y, &m); Fill({in.left + x, in.top + y, in.left + x + 1.5f, in.top + y + m.height}, 0, C(0xFFFFFF)); } }
    if (t.size() > 380) Text(std::to_wstring(t.size()) + L" / 500", P.tiny, {b.right - 80, b.bottom - 18, b.right - 10, b.bottom}, C(kDim), RIGHT); FocusRing(i, b, 9); p.y += h + 14;
}

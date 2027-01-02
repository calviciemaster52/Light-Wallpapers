// La página «Galería»: ver, buscar, votar, descargar y compartir fondos. La incluye panel.cpp. Las pantallas de la cuenta van en cuenta.h; las reseñas, denuncias y fondos propios, en resenas.h.
// Todo lo de internet va en otros hilos y solo mientras esta página está abierta. En cola quedan las miniaturas que se ven.
static struct { SRWLOCK lock = SRWLOCK_INIT; std::vector<Shared> want; std::vector<std::wstring> asked; HANDLE wake = nullptr; } N;
enum { NET_THUMB, NET_FOUND, NET_NEWS, NET_BACK };
struct Chore { std::function<void()> work, done; };
static void Away(std::function<void()> work, std::function<void()> done) {      // algo que espera a la red: work va en otro hilo y done, después, en el de la ventana
    CloseHandle(CreateThread(nullptr, 0, [](void* p) -> DWORD { CoInitializeEx(nullptr, COINIT_MULTITHREADED); ((Chore*)p)->work(); CoUninitialize(); PostMessageW(P.wnd, WMA_NET, NET_BACK, (LPARAM)p); return 0; }, new Chore{std::move(work), std::move(done)}, 0, nullptr));
}
static const wchar_t* const kTags[][2] = {{L"Anime", L"Anime"}, {L"Naturaleza", L"Nature"}, {L"Espacio", L"Space"}, {L"Ciudad", L"City"}, {L"Abstracto", L"Abstract"}, {L"Juegos", L"Games"}, {L"Cine y series", L"Film and TV"}, {L"Dibujo", L"Artwork"}, {L"Ciencia ficción", L"Sci-fi"}, {L"Fantasía", L"Fantasy"}, {L"Coches", L"Cars"}, {L"Animales", L"Animals"}, {L"Música", L"Music"}, {L"Retro", L"Retro"}, {L"Minimalista", L"Minimal"}, {L"Relajante", L"Relaxing"}, {L"Otros", L"Other"}};      // hasta tres por fondo, separadas por comas
static bool Tagged(const Shared& g, int k) { return (L"," + g.tag + L",").find(L"," + std::wstring(kTags[k][0]) + L",") != g.tag.npos; }
static std::wstring TagsOf(const Shared& g) { std::wstring r; for (int k = 0; k < (int)std::size(kTags); k++) if (Tagged(g, k)) r += (r.empty() ? L"" : L", ") + std::wstring(Tr(kTags[k][0], kTags[k][1])); return r.empty() ? g.tag : r; }
static const wchar_t* const kLicenses[] = {L"CC BY 4.0", L"CC BY-NC 4.0", L"CC0"};

static void Thumbs(const Shared& s) {
    if (std::find(N.asked.begin(), N.asked.end(), s.id) != N.asked.end()) return; N.asked.push_back(s.id); AcquireSRWLockExclusive(&N.lock); N.want.push_back(s); ReleaseSRWLockExclusive(&N.lock);
    if (!N.wake) { N.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); for (int k = 0; k < 3; k++) CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { for (;;) { Shared n; bool more; AcquireSRWLockExclusive(&N.lock); if (!N.want.empty()) { n = N.want.back(); N.want.pop_back(); } more = !N.want.empty(); ReleaseSRWLockExclusive(&N.lock); if (more) SetEvent(N.wake); if (n.id.empty()) { WaitForSingleObject(N.wake, INFINITE); continue; } auto p = n.kind == L"foto" ? CloudFaceFile(n.photo) : GalleryThumb(n); PostMessageW(P.wnd, WMA_NET, NET_THUMB, (LPARAM)new std::wstring(p.empty() ? L"" : n.id + L"|" + p)); } }, nullptr, 0, nullptr)); }
    SetEvent(N.wake);
}
static void Newest() { P.newer = CfgGet(L"nueva", L""); if (Newer(P.newer) && CfgGet(L"luego", L"") != P.newer) P.notice = 3; Repaint(); }      // «Ahora no» vale para esa versión; en Ajustes sigue estando
static void LookNews() { if (P.news == 1) return; P.news = 1; Repaint(); CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { PostMessageW(P.wnd, WMA_NET, NET_NEWS, LookNew(false)); return 0; }, nullptr, 0, nullptr)); }
static void GoPage(int page, int part);
#include "cuenta.h"

// ---------- La lista ----------
// Sale de dos sitios: el índice de GitHub, con los de la casa, que está siempre; y el servidor de cuentas, con los de la gente, los votos y las notas. Si el servidor no contesta, queda el índice.
static struct { std::vector<Shared> base, cloud; int page = 0, up = 0, gen = 0; bool more = false, busy = false; std::wstring why, author, name, voting; } Sh;      // up: 0 sin preguntar, 1 contesta, 2 no; gen: la última búsqueda, para tirar las respuestas viejas; author y name: «Más de…»
static bool Had(const Shared& g) { auto id = CfgIn(L"galeria", g.id); return !id.empty() && std::any_of(P.items.begin(), P.items.end(), [&](auto& i) { return i.id == id; }); }
static bool Social(const Shared& g) { return (g.net || g.house) && g.state != L"rechazado"; }      // está en el servidor: se puede votar, reseñar y denunciar
static bool Own(const Shared& g) { return G.in && !g.user.empty() && g.user == CloudUser(); }
static const wchar_t* KindName(const Shared& g) { return g.kind == L"video" ? Tr(L"Vídeo", L"Video") : g.kind == L"creado" ? Tr(L"Creación animada", L"Animated creation") : Tr(L"Imagen", L"Picture"); }
static bool Fits(const Shared& g, bool all) {      // all: todos los filtros; si no, solo los que el servidor no conoce
    if (((P.sift & 8) && g.h < 2160 && g.w < 3840) || ((P.sift & 16) && !g.soundBytes) || ((P.sift & 32) && Had(g))) return false; if (!all) return true;
    if (((P.sift & 1) && g.kind != L"video") || ((P.sift & 2) && g.kind != L"imagen") || ((P.sift & 4) && g.kind != L"creado") || (P.tag && !Tagged(g, P.tag - 1)) || (!Sh.author.empty() && g.user != Sh.author)) return false; return Match(g.title + L" " + g.author + L" " + g.tag + L" " + KindName(g), P.field[L"#galeria"]);
}
static void Rebuild() {      // junta las dos listas en la que se ve
    if (Sh.up == 2 ? P.sort == 1 || P.sort == 2 : P.sort > 2) P.sort = 0; bool live = Sh.up == 1, sure = live && !Sh.busy; std::vector<Shared> v; auto in = [](std::vector<Shared>& l, const std::wstring& id) { return std::find_if(l.begin(), l.end(), [&](auto& g) { return g.id == id; }); };
    if (live) for (auto g : Sh.cloud) {
        if (g.house) { if (auto b = in(Sh.base, g.id); b != Sh.base.end()) { auto s = *b; s.house = true; s.voted = g.voted; s.votes = g.votes; s.stars = g.stars; s.reviews = g.reviews; s.myStars = g.myStars; s.myText = g.myText; g = s; } else if (P.shopState == 2) continue; }      // los archivos de la casa, los que dice el índice
        if (Fits(g, !sure)) v.push_back(g);
    }
    if (!live || (sure && !Sh.more)) for (auto& b : Sh.base) if (in(v, b.id) == v.end() && Fits(b, true)) v.push_back(b);
    if (!live && P.sort == 3) std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.used > b.used; }); if (!live && P.sort == 4) std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.bytes < b.bytes; }); P.shop = std::move(v); Repaint();
}
static void Seek_(bool next) {      // pregunta al servidor: la primera página de lo que se busca, o la siguiente
    if (next && (Sh.busy || !Sh.more)) return; int gen = ++Sh.gen, page = next ? Sh.page + 1 : 1; Sh.busy = true; Seek q; q.text = P.field[L"#galeria"]; if (P.tag) q.tag = kTags[P.tag - 1][0]; q.kind = P.sift & 1 ? L"video" : P.sift & 2 ? L"imagen" : P.sift & 4 ? L"creado" : L""; q.author = Sh.author; q.sort = P.sort < 3 ? P.sort : 0;
    auto out = std::make_shared<std::vector<Shared>>(); auto more = std::make_shared<bool>(false); auto f = std::make_shared<Fault>(); Away([=] { *f = CloudList(q, page, *out, *more); }, [=] {
        if (gen != Sh.gen) return; Sh.busy = false; if (*f && next) { Sh.more = false; Say(FaultSaid(*f)); } else if (*f) { Sh.up = 2; Sh.why = FaultSaid(*f); Sh.author.clear(); }
        else { Sh.up = 1; Sh.page = page; Sh.more = *more; if (!next) Sh.cloud.clear(); for (auto& g : *out) if (std::none_of(Sh.cloud.begin(), Sh.cloud.end(), [&](auto& o) { return o.id == g.id; })) Sh.cloud.push_back(g); } Rebuild();
    });
}
static void Sifted(bool typing = false) {      // ha cambiado lo que se busca: se filtra al momento lo que ya hay y se pregunta al servidor
    P.scroll = 0; if (Sh.up == 1) Sh.busy = true; Rebuild(); if (Sh.up == 2) return; SetTimer(P.wnd, 78, typing ? 350 : 10, [](HWND w, UINT, UINT_PTR id, DWORD) { KillTimer(w, id); Seek_(false); });
}
static bool Widen() {      // Escape en la galería: cierra la ficha y después quita lo buscado, antes de volver al inicio
    if (!P.pick.empty()) { P.pick.clear(); Repaint(); return true; } auto& t = P.field[L"#galeria"]; if (t.empty() && Sh.author.empty()) return false; t.clear(); Sh.author.clear(); Sifted(); return true;
}
static void LoadShop() {
    if (P.shopState != 1) {
        bool ask = !P.shopState; P.shopState = 1; N.asked.clear(); auto all = std::make_shared<std::vector<Shared>>(); auto ok = std::make_shared<bool>(false);
        Away([=] { std::wstring newer; *ok = GalleryIndex(*all, newer); }, [=] { P.shopState = *ok ? 2 : 3; if (*ok) { Sh.base = *all; Away([all] { GalleryCounts(*all); }, [all] { for (auto& g : Sh.base) for (auto& n : *all) if (n.id == g.id) g.used = n.used; Rebuild(); }); } Rebuild(); });
        if (ask) { auto mine = std::make_shared<bool>(false); Away([mine] { *mine = GalleryOwner(); }, [mine] { P.owner = *mine; }); G.in = CloudIn(); if (G.in) { G.me.user = CloudUser(); Meet(); } }
    }
    Seek_(false);
}
static std::vector<std::wstring> Mine() { std::vector<std::wstring> v; for (auto& i : P.items) if ((i.id.rfind(L"video:", 0) == 0 || IsPicture(i.id) || IsCreation(i.id)) && CfgIn(L"autores", i.id).empty()) { if (IsCreation(i.id)) { Creation c; if (!ReadCreation(CreationPath(i.id.substr(7)), c) || c.layers[0].style() == 5) continue; } v.push_back(i.id); } return v; }
static void Share(const std::wstring& id) { Need([id] {
    if (P.share.empty()) P.mine = Mine(); if (std::find(P.mine.begin(), P.mine.end(), id) == P.mine.end()) { Say(Tr(L"Las creaciones con un vídeo de fondo todavía no se pueden compartir.", L"Creations with a video background can't be shared yet.")); return; }
    if (P.page != PAGE_GALLERY) GoPage(PAGE_GALLERY, -1); if (G.view != G_SHOP) Show_(G_SHOP); P.share = id; P.scroll = 0; P.field[L"#titulo"] = TitleOf(id); P.giveMine = false; P.giveSound = false; if (!P.shopState) LoadShop(); Repaint();
}); }
static std::wstring GivenTags() { std::wstring r; for (int k = 0; k < (int)std::size(kTags); k++) if (P.giveTag >> k & 1) r += (r.empty() ? L"" : L",") + std::wstring(kTags[k][0]); return r.empty() ? kTags[std::size(kTags) - 1][0] : r; }
static float Tags(float x, float y, float w, const wchar_t* tag) {      // las categorías, hasta tres; devuelve dónde acaban
    float q = x; for (int k = 0; k < (int)std::size(kTags); k++) { auto t = Tr(kTags[k][0], kTags[k][1]); float tw = Width(t, P.body) + 24; if (q + tw > x + w) { q = x; y += 37; } D2D1_RECT_F c{q, y, q + tw, y + 31}; bool is = P.giveTag >> k & 1; int i = AddHit(c, [k] { int n = 0; for (int b = 0; b < (int)std::size(kTags); b++) n += P.giveTag >> b & 1; if (!(P.giveTag >> k & 1) && n >= 3) { Say(Tr(L"Tres como mucho: quita alguna antes.", L"Three at most: remove one first.")); return; } P.giveTag ^= 1 << k; }); float on = To(tag + std::to_wstring(k), is ? 1.f : 0.f); Fill(c, 15.5f, C(0xFFFFFF, P.hot == i ? .12f : .065f)); FillAcc(c, 15.5f, on); Text(t, P.body, {q, y + 5, q + tw, y + 29}, Mix(0xC3CADE, kOn, on), CENTER); FocusRing(i, c, 15.5f); q += tw + 7; } return y + 44;
}
static long long Waits() { return G.me.next - _time64(nullptr); }      // segundos que faltan para poder subir otro
static void Publish() {
    EndEdit(true); auto t = P.field[L"#titulo"]; if (t.find_first_not_of(L' ') == t.npos) { Say(Tr(L"Falta el título.", L"The title is missing.")); StartField(L"#titulo"); return; } if (Waits() > 0) { Say(FaultSaid({"limite_subida", "", (int)std::min(Waits(), 7200ll)})); return; }
    if (!P.giveMine) { Say(Tr(L"Marca la casilla: solo se comparte lo que es tuyo o tienes permiso para compartir.", L"Tick the box: only share what is yours or you are allowed to share.")); return; } for (auto q : P.queue) if (q->key == L"subir") return; if (P.busy && P.busy->key == L"subir") return;
    struct Sent { Upload u; std::wstring state, error; Fault f; }; auto s = std::make_shared<Sent>(Sent{{P.share, t, L"", GivenTags(), kLicenses[P.giveLicense], P.giveSound}}); auto k = new Task; k->name = t; k->key = L"subir"; k->step = STEP_CLEAN;
    k->work = [s](Task* t) { s->f = CloudUpload(s->u, s->state, Report, t, t->stop, s->error); if (s->f && s->error.empty()) s->error = FaultSaid(s->f); };
    k->done = [s](Task*) { if (s->f) { if (s->f.code == "sesion") Failed_(s->f); else Say(s->error); Meet(); return; } P.share.clear(); P.scroll = 0; Say(s->state == L"revision" ? Tr(L"¡Enviado! Tu primer fondo lo mira antes una persona. Puedes seguirlo en «Mis fondos».", L"Sent! Your first wallpaper is checked by a person. You can follow it in My wallpapers.") : Tr(L"¡Publicado! Ya lo puede ver todo el mundo.", L"Published! Everyone can see it now.")); Meet(); LoadShop(); }; Enqueue(k);
}
#include "resenas.h"
static void Withdraw(const Shared& g) {      // uno de la casa: solo quien lleva los repositorios
    if (Prompt(Tr(L"Retirar de la galería", L"Remove from the gallery"), Tr(L"¿Retirar «", L"Remove \"") + g.title + Tr(L"» de la galería?\nQuien ya lo tenga lo conserva.", L"\" from the gallery?\nAnyone who already has it keeps it."), {Tr(L"Retirar", L"Remove"), Tr(L"Cancelar", L"Cancel")})) return;
    Say(Tr(L"Retirándolo…", L"Removing it…")); auto e = std::make_shared<std::wstring>(); auto ok = std::make_shared<bool>(false); Away([=, id = g.id] { *ok = GalleryDrop(id, *e); }, [=, id = g.id] { if (!*ok) { Say(*e); return; } Say(Tr(L"Retirado.", L"Removed.")); Gone(id); });
}
static void Arrived(int what, LPARAM lp) {
    if (what == NET_BACK) { auto c = (Chore*)lp; c->done(); delete c; }
    else if (what == NET_NEWS) { P.news = lp ? 3 : 2; Newest(); }
    else if (what == NET_FOUND) { auto f = (std::pair<std::vector<Found>, int>*)lp; P.found = std::move(f->first); P.other = f->second; P.looked = true; for (auto it = P.pics.begin(); it != P.pics.end();) it = it->first.rfind(L"otro:", 0) == 0 ? P.pics.erase(it) : std::next(it); MarkFound(); for (auto& x : P.found) x.take = !x.have && !x.scene; delete f; }
    else if (what == NET_THUMB) { auto s = (std::wstring*)lp; auto c = s->find(L'|'); N.asked.erase(std::remove(N.asked.begin(), N.asked.end(), s->substr(0, c)), N.asked.end()); if (c != s->npos && Target()) { Com<IWICBitmapDecoder> d; P.wic->CreateDecoderFromFilename(s->c_str() + c + 1, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put()); Decode(d, P.pics[s->substr(0, c)]); } delete s; }
    Repaint();
}
static void Get(const Shared& g, bool quiet = false) {
    if (P.busy && P.busy->key == g.id) return; for (auto t : P.queue) if (t->key == g.id) return;
    auto id = CfgIn(L"galeria", g.id); if (!id.empty() && std::any_of(P.items.begin(), P.items.end(), [&](auto& i) { return i.id == id; })) { Use(id); Say(Tr(L"Puesto.", L"In use.")); return; }
    auto j = std::make_shared<Job>(); j->src = g.title; j->from = g; j->quiet = quiet; Import(j);
}
static std::wstring Weight(ULONGLONG b) { wchar_t t[32]; swprintf_s(t, b < 1048576 ? L"%.0f KB" : L"%.0f MB", b < 1048576 ? std::ceil(b / 1024.) : b / 1048576.); return t; }
static float ShareForm(float l, float r, float y) {      // devuelve dónde acaba
    static float tall = 524; float cw = (r - l) * .40f, from = y; D2D1_RECT_F b{l, y, r, y + tall}; Box(b); float x = l + 24; D2D1_RECT_F img{x, y + 24, x + cw - 24, y + 24 + (cw - 24) * 9 / 16}; Fill(img, 12, C(0xFFFFFF, .05f)); Picture(ThumbOf(P.share), img, img, 12); float yy = img.bottom + 14;
    auto& all = P.mine; if (all.size() > 1) for (int k = 0; k < 2; k++) { float bw = (img.right - img.left - 10) / 2; Button(k ? L"\xE76C" : L"\xE76B", k ? Tr(L"Siguiente", L"Next") : Tr(L"Anterior", L"Previous"), {x + k * (bw + 10), yy, x + k * (bw + 10) + bw, yy + 38}, false, [k] { auto& all = P.mine; auto i = std::find(all.begin(), all.end(), P.share) - all.begin(); auto id = all[size_t(i + (k ? 1 : (int)all.size() - 1)) % all.size()]; EndEdit(true); Share(id); }); }
    if (all.size() > 1) yy += 52; std::wstring note = Tr(L"Se sube una copia nueva y limpia: sin ubicación, sin el nombre de tu archivo y sin ningún dato de tu equipo. Solo se verán tu nombre y lo que escribas aquí.", L"A fresh, clean copy is uploaded: no location, no file name and nothing about your PC. Only your name and what you type here will be seen."); float nh = Tall(note, P.wrap, img.right - x); Text(note, P.wrap, {x, yy, img.right, yy + nh + 4}, C(kDim)); float left = yy + nh + 20;
    x = img.right + 28; float w = r - 24 - x; yy = y + 22; auto label = [&](const wchar_t* t) { Text(t, P.body, {x, yy, x + w, yy + 22}, C(kLabel)); yy += 25; };
    { auto& m = G.me; auto n = m.name.empty() ? CloudUser() : m.name; Avatar(m.photo, n, x, yy, 32, P.mid); Text(Tr(L"Se publicará como ", L"It will be published as ") + n, P.body, {x + 42, yy + 6, x + w, yy + 28}, C(kText)); yy += 44; }
    label(Tr(L"Título", L"Title")); D2D1_RECT_F tb{x, yy, x + w, yy + 38}; Field(L"#titulo", Tr(L"Ponle un nombre", L"Give it a name"), nullptr, tb); Hear(tb, Tr(L"Título", L"Title"), LEFT); yy += 52;
    label(Tr(L"Categorías, hasta tres", L"Categories, up to three")); yy = Tags(x, yy, w, L"da");
    label(Tr(L"Qué pueden hacer los demás con él", L"What others may do with it")); Segments(x, yy, w, 34, {Tr(L"Usarlo citándote", L"Use, crediting you"), Tr(L"Citar y no vender", L"Credit, no sales"), Tr(L"Lo que quieran", L"Anything")}, P.giveLicense, [](int k) { P.giveLicense = k; }); yy += 50;
    auto tick = [&](const wchar_t* key, const wchar_t* text, bool on, void (*flip)()) { D2D1_RECT_F c{x - 6, yy, x + w + 6, yy + 40}; int i = AddHit(c, flip); if (P.hot == i) Fill(c, 9, C(0xFFFFFF, .05f)); Text(text, P.body, {x, yy + 10, x + w - 56, yy + 32}, C(kText)); Toggle(key, on, x + w, yy + 20); FocusRing(i, c, 9); yy += 42; };
    if (P.share.rfind(L"video:", 0) == 0) tick(L"consonido", Tr(L"Incluir su sonido", L"Include its sound"), P.giveSound, [] { P.giveSound = !P.giveSound; }); tick(L"esmio", Tr(L"Es mío o tengo permiso para compartirlo", L"It is mine or I am allowed to share it"), P.giveMine, [] { P.giveMine = !P.giveMine; }); yy += 8;
    { auto wait = Waits(); std::wstring s = wait > 0 ? Tr(L"Se puede subir uno cada hora. Podrás subir otro ", L"You can upload one an hour. You can upload another ") + WaitSaid(wait) + L"." : Tr(L"Se puede subir uno cada hora. El primero lo revisa una persona antes de publicarse.", L"You can upload one an hour. The first is checked by a person before it is published."); float h = Tall(s, P.wrap, w); Text(s, P.wrap, {x, yy, x + w, yy + h + 4}, C(wait > 0 ? kText : kDim)); yy += h + 14; }
    Button(L"\xE711", Tr(L"Cancelar", L"Cancel"), {x, yy, x + 130, yy + 42}, false, [] { EndEdit(true); P.share.clear(); P.scroll = 0; }); Button(L"\xE72D", Tr(L"Publicar", L"Publish"), {x + w - 190, yy, x + w, yy + 42}, Waits() <= 0, Publish); yy += 66; float end = std::max(yy, left) - from; if (std::abs(end - tall) > .5f) { tall = end; P.moving = true; } return from + tall;
}
// Las ideas de Light Creator, listas para poner: vienen dentro del programa, así que la galería tiene algo bueno también sin internet.
static int Ideas(); static std::wstring IdeaName(int k); static std::shared_ptr<const Creation> IdeaDoc(int k); static void PutIdea(int k);
static float House(float l, float r, float y) {      // devuelve dónde acaba
    std::vector<int> V; for (int k = 0; k < Ideas(); k++) if (Match(IdeaName(k), P.field[L"#galeria"])) V.push_back(k); if (V.empty()) return y;
    Text(Tr(L"De la casa", L"House collection"), P.head, {l, y, r, y + 26}, C(kText)); Text(Tr(L"Ya vienen con el programa: un clic y puestos. Después puedes cambiarlos en Light Creator.", L"They come with the app: one click and they're on. You can change them later in Light Creator."), P.body, {l, y + 26, r, y + 48}, C(kDim)); y += 60;
    float gap = 15; int cols = std::max(1, int((r - l + gap) / (222 + gap))); float cw = (r - l - gap * (cols - 1)) / cols, ch = cw * 9 / 16 + 24; for (int n = 0; n < (int)V.size(); n++) { int k = V[n]; float x = l + n % cols * (cw + gap), q = y + n / cols * (ch + 14); Tile({x, q, x + cw, q + ch}, L"idea" + std::to_wstring(k), IdeaName(k), [k] { return IdeaDoc(k); }, [k] { PutIdea(k); }); }
    return y + (int(V.size()) + cols - 1) / cols * (ch + 14);
}
// ---------- La página ----------
static void Reload() { if (G.in) Meet(); LoadShop(); }
static std::wstring Doing(const Shared& g) { if (P.busy && P.busy->key == g.id) return P.progress > 0 ? std::to_wstring(P.progress) + L" %" : Tr(L"Descargando…", L"Downloading…"); for (auto t : P.queue) if (t->key == g.id) return Tr(L"En cola", L"Queued"); return L""; }
static std::wstring Facts(const Shared& g) { return g.author + L" · " + (g.kind == L"creado" ? Tr(L"Creación · ", L"Creation · ") : g.h >= 2160 ? L"4K · " : g.h >= 1080 ? L"HD · " : L"") + (g.kind == L"video" ? std::to_wstring(g.seconds) + L" s · " : std::wstring()) + Weight(g.bytes + g.soundBytes) + (g.soundBytes ? L" · ♪" : L""); }
static void Choose(const Shared& g) {      // todo lo que se puede hacer con uno
    P.menu.clear(); P.menu.push_back({L"\xE896", Tr(L"Poner este fondo", L"Set this wallpaper"), [g] { Get(g); }}); if (Social(g)) P.menu.push_back({L"\xE8BD", Tr(L"Ver las reseñas", L"See the reviews"), [g] { OpenTalk(g); }});
    P.menu.push_back({L"\xE77B", Tr(L"Más de ", L"More by ") + g.author, [g] { EndEdit(true); P.tag = 0; if (g.user.empty()) { Sh.author.clear(); P.field[L"#galeria"] = g.author; } else { Sh.author = g.user; Sh.name = g.author; P.field[L"#galeria"].clear(); } Sifted(); }});
    if (Social(g) && !Own(g)) P.menu.push_back({L"\xE7C1", Tr(L"Denunciar", L"Report"), [g] { OpenReport(g.id, false, g.title); }}); if (Own(g)) { P.menu.push_back({L"\xE70F", Tr(L"Cambiar los datos", L"Change the details"), [g] { OpenEdit(g); }}); P.menu.push_back({L"\xE74D", Tr(L"Retirar de la galería", L"Remove from the gallery"), [g] { DropMine(g); }}); } else if (P.owner && !g.net) P.menu.push_back({L"\xE74D", Tr(L"Retirar de la galería", L"Remove from the gallery"), [g] { Withdraw(g); }}); ShowMenu();
}
static void ShareOne() { auto all = Mine(); if (all.empty()) Say(Tr(L"Añade antes un vídeo o una imagen tuya, o crea un fondo en «Crear».", L"Add one of your videos or pictures first, or make a wallpaper in Create.")); else Share(std::find(all.begin(), all.end(), P.current) != all.end() ? P.current : all[0]); }
static void AccountMenu(float x, float y) {
    P.menu.clear(); P.menu.push_back({L"\xE77B", Tr(L"Mi perfil", L"My profile"), [] { OpenMe(); }}); P.menu.push_back({L"\xE8F1", Tr(L"Mis fondos", L"My wallpapers"), [] { OpenMine(); }}); if (G.me.admin) P.menu.push_back({L"\xE9D5", Tr(L"Revisar lo pendiente", L"Review queue"), [] { OpenQueue(); }}); P.menu.push_back({L"\xF3B1", Tr(L"Cerrar sesión", L"Sign out"), [] { SignOut(false); }}); ShowMenu(); P.menuAt = {x, y};
}
static void Bar(const wchar_t* icon, const wchar_t* title, const std::wstring& sub, float l, float r, float y, bool retry, bool rolls = true) {      // un aviso a lo ancho
    D2D1_RECT_F b{l, y, r, y + 64}; Box(b); Text(icon, P.icon, {l + 18, y + 21, l + 44, y + 46}, C(kLabel), CENTER); Text(title, P.mid, {l + 58, y + 11, r - 170, y + 34}, C(kText)); Text(sub, P.body, {l + 58, y + 33, r - 170, y + 56}, C(kDim)); if (retry) Button(L"\xE72C", Tr(L"Reintentar", L"Try again"), {r - 158, y + 12, r - 14, y + 52}, false, Reload, rolls);
}
static void Shop(float slide) {
    float l = kNav + kPad, r = P.w - kPad, top = kTop + 78, bottom = P.h - 14; if (!P.shopState) LoadShop(); static std::wstring typed; if (P.field[L"#galeria"] != typed) { typed = P.field[L"#galeria"]; Sifted(true); }
    if (!P.share.empty()) {
        Mini(L"\xE72B", L"atras", {l, kTop + 12, l + 38, kTop + 50}, true, [] { StepBack(); }); Header(l + 54, Tr(L"Compartir un fondo", L"Share a wallpaper"), Tr(L"Cualquiera podrá verlo y descargarlo", L"Anyone will be able to see it and download it"), P.busy ? r - 350 : r); if (P.busy) Progress(r);
        static float tall = 540; P.maxScroll = std::max(0.f, tall - (bottom - top) + 8); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); P.clipTop = top - 6; P.clipBottom = bottom; P.rt->PushAxisAlignedClip({l - 10, top - 6, r + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); size_t n = P.hits.size(); float y = top - To(L"desplaza", P.scroll) + slide; tall = ShareForm(l, r, y) - y; for (; n < P.hits.size(); n++) P.hits[n].scrolls = true; P.rt->PopAxisAlignedClip(); return;
    }
    if (P.busy) { Header(l, Tr(L"Galería", L"Gallery"), Tr(L"Fondos compartidos por la gente, y los de la casa", L"Wallpapers shared by people, and the house collection"), r - 350); Progress(r); }
    else {
        float x = r - 176; Button(L"\xE72D", Tr(L"Compartir uno", L"Share one"), {x, kTop + 12, r, kTop + 50}, true, ShareOne);
        if (G.in) { auto n = G.me.name.empty() ? CloudUser() : G.me.name; float w = std::min(Width(n, P.mid) + 76, 200.f); D2D1_RECT_F b{x - 10 - w, kTop + 12, x - 10, kTop + 50}; int i = AddHit(b, [b] { AccountMenu(b.left, b.bottom + 4); }); P.hits[i].tip = Tr(L"Tu cuenta", L"Your account"); Box(b, To(L"cuenta", P.hot == i ? 1.f : 0.f)); Avatar(G.me.photo, n, b.left + 6, b.top + 6, 26, P.body); Text(n, P.mid, {b.left + 40, b.top + 9, b.right - 26, b.bottom}, C(kText)); Text(L"\xE70D", P.iconS, {b.right - 26, b.top + 13, b.right - 8, b.bottom}, C(kLabel), CENTER); FocusRing(i, b, 10); x = b.left; }
        else { Button(L"\xE77B", Tr(L"Entrar", L"Sign in"), {x - 126, kTop + 12, x - 10, kTop + 50}, false, [] { OpenIn(); }); x -= 126; }
        Mini(L"\xE72C", L"recarga", {x - 48, kTop + 12, x - 10, kTop + 50}, P.shopState != 1 && !Sh.busy, Reload); Header(l, Tr(L"Galería", L"Gallery"), Tr(L"Fondos compartidos por la gente, y los de la casa", L"Wallpapers shared by people, and the house collection"), x - 60);
    }
    bool live = Sh.up != 2, wide = P.tag || P.sift || !Sh.author.empty() || !P.field[L"#galeria"].empty();
    if (P.shop.empty() && !wide) {      // sin nada de internet: se dice por qué, y debajo lo que ya se tiene
        bool wait = P.shopState == 1 || Sh.busy || !Sh.up, bad = !wait && (P.shopState == 3 || Sh.up == 2); float sc = To(L"desplaza", P.scroll), y = top - sc + slide; P.clipTop = top - 6; P.clipBottom = bottom; P.rt->PushAxisAlignedClip({l - 10, top - 6, r + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
        Bar(wait ? L"\xE895" : bad ? L"\xEB55" : L"\xE8F1", wait ? Tr(L"Cargando la galería…", L"Loading the gallery…") : bad ? Tr(L"No se puede abrir la galería", L"The gallery cannot be opened") : Tr(L"Todavía no hay fondos", L"No wallpapers yet"), wait ? Tr(L"Un momento.", L"One moment.") : bad ? Tr(L"Comprueba tu conexión a internet.", L"Check your internet connection.") : Tr(L"Los que se compartan aparecerán aquí.", L"The ones that get shared will show up here."), l, r, y, bad);
        y = House(l, r, y + 86); P.rt->PopAxisAlignedClip(); P.maxScroll = std::max(0.f, y + sc - slide - bottom + 8); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); return;
    }
    // Buscar y filtrar
    float cx = l; if (!Sh.author.empty()) { std::wstring s = Tr(L"De ", L"By ") + Sh.name; float w = std::min(Width(s, P.body) + 48, 190.f); D2D1_RECT_F b{l, top - 4, l + w, top + 28}; int i = AddHit(b, [] { Sh.author.clear(); Sifted(); }); P.hits[i].tip = Tr(L"Quitar este filtro y ver los de todos", L"Clear this filter and see everyone's"); Fill(b, 16, C(kAcc, P.hot == i ? .45f : .30f)); Text(s, P.body, {b.left + 14, b.top + 5, b.right - 28, b.bottom}, C(kText)); Text(L"\xE711", P.iconS, {b.right - 28, b.top + 9, b.right - 8, b.bottom}, C(kText), CENTER); FocusRing(i, b, 16); cx = b.right + 8; }
    static std::vector<int> has; has.clear(); std::vector<std::wstring> names{Tr(L"Todos", L"All")}; int sel = 0; for (int k = 0; k < (int)std::size(kTags); k++) if (live || P.tag == k + 1 || std::any_of(Sh.base.begin(), Sh.base.end(), [k](auto& g) { return Tagged(g, k); })) { has.push_back(k + 1); names.push_back(Tr(kTags[k][0], kTags[k][1])); if (P.tag == k + 1) sel = (int)has.size(); }
    MoreChips(cx, top - 4, r - 506, names, sel, L"cat", [](int k) { P.tag = k > 0 && k <= (int)has.size() ? has[k - 1] : 0; Sifted(); });
    static const wchar_t* const sifts[] = {Tr(L"Solo vídeos", L"Videos only"), Tr(L"Solo imágenes", L"Pictures only"), Tr(L"Solo creaciones", L"Creations only"), Tr(L"En 4K", L"In 4K"), Tr(L"Con sonido", L"With sound"), Tr(L"Que no tengo", L"That I don't have")};
    { int n = 0; for (int k = 0; k < 6; k++) n += P.sift >> k & 1; D2D1_RECT_F b{r - 492, top - 5, r - 376, top + 29}; int i = AddHit(b, [b] { P.menu.clear(); for (int k = 0; k < 6; k++) P.menu.push_back({P.sift >> k & 1 ? L"\xE73E" : L"", sifts[k], [k] { P.sift ^= 1 << k; if (k < 3 && P.sift >> k & 1) P.sift &= ~7 | 1 << k; Sifted(); }}); if (P.sift) P.menu.push_back({L"\xE711", Tr(L"Quitar filtros", L"Clear filters"), [] { P.sift = 0; Sifted(); }}); ShowMenu(); P.menuAt = {b.left, b.bottom + 4}; }); if (n) Fill(b, 9, C(kAcc, .30f)); else Fill(b, 9, C(0xFFFFFF, P.hot == i ? .11f : .07f)); Text(L"\xE71C", P.iconS, {b.left + 10, b.top + 11, b.left + 30, b.bottom}, C(kLabel), CENTER); Text(Tr(L"Filtros", L"Filters") + (n ? L" (" + std::to_wstring(n) + L")" : std::wstring()), P.body, {b.left + 34, b.top + 7, b.right - 4, b.bottom}, C(kText)); FocusRing(i, b, 9); }
    Field(L"#galeria", Tr(L"Buscar", L"Search"), L"\xE721", {r - 190, top - 5, r, top + 29});
    static const wchar_t* const sorts[] = {Tr(L"Recientes", L"Newest"), Tr(L"Más votados", L"Most voted"), Tr(L"Mejor valorados", L"Best rated"), Tr(L"Más descargados", L"Most downloaded"), Tr(L"Más ligeros", L"Lightest")};      // los dos del medio los sabe el servidor; los dos últimos, el índice
    { D2D1_RECT_F b{r - 366, top - 5, r - 200, top + 29}; int i = AddHit(b, [b, live] { P.menu.clear(); for (int k : {0, live ? 1 : 3, live ? 2 : 4}) P.menu.push_back({P.sort == k ? L"\xE73E" : L"", sorts[k], [k] { P.sort = k; Sifted(); }}); ShowMenu(); P.menuAt = {b.left, b.bottom + 4}; }); P.hits[i].tip = Tr(L"Ordenar", L"Sort by"); Fill(b, 9, C(0xFFFFFF, P.hot == i ? .11f : .07f)); Text(sorts[P.sort], P.body, {b.left + 12, b.top + 7, b.right - 26, b.bottom}, C(kText)); Text(L"\xE70D", P.iconS, {b.right - 26, b.top + 11, b.right - 8, b.bottom}, C(kLabel), CENTER); FocusRing(i, b, 9); }
    top += 44; if (!live) { Bar(L"\xEB55", Sh.why.c_str(), Tr(L"Mientras tanto, estos de la casa se pueden usar igual.", L"Meanwhile, these house ones can still be used."), l, r, top - 2, true, false); top += 76; }
    // Las fichas
    auto& V = P.shop; auto pick = std::find_if(V.begin(), V.end(), [](auto& g) { return g.id == P.pick; }); float R = r; if (pick != V.end()) R = r - std::clamp((r - l) * .32f, 250.f, 330.f) - 16;      // con uno elegido, su ficha ocupa la derecha
    float gap = 15; int cols = std::max(1, int((R - l + gap) / (222 + gap))); float cw = (R - l - gap * (cols - 1)) / cols, ch = cw * 9 / 16, step = ch + 70; int n = (int)V.size(); bool house = !P.tag && !(P.sift & ~4) && Sh.author.empty() && !(live && Sh.more), wait = live && (Sh.busy || !Sh.up); static float tall = 0; float end = (n + cols - 1) / cols * step; P.maxScroll = std::max(0.f, end + (house ? tall : wait ? 40 : 0) - (bottom - top) + 8); P.scroll = std::clamp(P.scroll, 0.f, P.maxScroll); float sc = To(L"desplaza", P.scroll); P.clipTop = top - 6; P.clipBottom = bottom;
    if (live && Sh.more && !Sh.busy && top + end - P.scroll < bottom + 300) Seek_(true);      // al acercarse al final se piden más
    P.rt->PushAxisAlignedClip({l - 10, top - 6, R + 10, bottom}, D2D1_ANTIALIAS_MODE_ALIASED); if (house) { float y = top + end - sc + slide + (n ? 10 : wait ? 50 : 0); tall = House(l, R, y) - y + 14 + (!n && wait ? 50 : 0); } if (wait && (!n || Sh.page)) { if (!n || !house) Text(Tr(L"Buscando…", L"Searching…"), P.body, {l, top + end - sc + 8, R, top + end - sc + 32}, C(kDim), CENTER); } else if (!n && (!house || tall < 20)) Text(P.sift || P.tag || !Sh.author.empty() ? Tr(L"Nada con esos filtros.", L"Nothing matches those filters.") : Tr(L"Nada con ese nombre.", L"Nothing by that name."), P.body, {l, top + 40, R, top + 64}, C(kDim), CENTER);
    for (int k = 0; k < n; k++) {
        auto& g = V[k]; float x = l + (k % cols) * (cw + gap), y = top + (k / cols) * step - sc + slide; if (y > bottom || y + step < top) { if ((y > bottom + 900 || y + step < top - 900) && g.id != P.pick) P.pics.erase(g.id); continue; } D2D1_RECT_F c{x, y, x + cw, y + ch + 57}, img{x + 3, y + 3, x + cw - 3, y + ch}; bool mine = Had(g), sel = g.id == P.pick, soc = Social(g); auto busy = Doing(g);
        int i = AddHit(c, [id = g.id] { P.pick = P.pick == id ? L"" : id; }, true, [g] { Choose(g); }); std::wstring act = !busy.empty() ? busy : mine ? Tr(L"Poner", L"Use") : Tr(L"Descargar", L"Download"); float bw = Width(act, P.mid) + 50; D2D1_RECT_F q{(x * 2 + cw - bw) / 2, y + ch / 2 - 18, (x * 2 + cw + bw) / 2, y + ch / 2 + 20}; int go = AddHit(q, [g] { Get(g); }, true);
        auto count = std::to_wstring(g.votes); D2D1_RECT_F v{img.left + 8, img.top + 8, img.left + 8 + 34 + Width(count, P.mid), img.top + 36}; int up = soc ? AddHit(v, [g] { Vote(g); }, true) : -2; if (soc) P.hits[up].tip = Own(g) ? Tr(L"Votos de tu fondo", L"Votes for your wallpaper") : g.voted ? Tr(L"Quitar tu voto", L"Remove your vote") : Tr(L"Votar este fondo", L"Vote for this wallpaper");
        float hot = To(L"g" + g.id, P.hot == i || P.hot == go || P.hot == up ? 1.f : 0.f), show = busy.empty() ? hot : 1.f; Fill(c, 14, sel ? C(kPicked, .6f) : C(0xFFFFFF, .05f * hot)); Fill(img, 12, C(0xFFFFFF, .05f)); auto p = P.pics.find(g.id); if (p == P.pics.end()) Thumbs(g); else if (p->second) Picture(p->second, img, img, 12); Stroke({img.left + .5f, img.top + .5f, img.right - .5f, img.bottom - .5f}, 12, sel ? C(kGlow) : C(0xFFFFFF, .10f + .22f * hot), sel ? 2.f : 1.f);
        if (show > .02f) { Fill(img, 12, C(kInk, .45f * show)); if (busy.empty()) FillAcc(q, 10, show); else Fill(q, 10, C(0x202A4A, .95f)); if (P.hot == go) Fill(q, 10, C(0xFFFFFF, .12f)); Text(mine ? L"\xE73E" : L"\xE896", P.iconS, {q.left + 12, q.top + 12, q.left + 32, q.bottom}, C(0xFFFFFF, show), CENTER); Text(act, P.mid, {q.left + 38, q.top + 9, q.right, q.bottom}, C(0xFFFFFF, show)); }
        if (P.busy && P.busy->key == g.id && P.progress > 0) { D2D1_RECT_F b{img.left + 12, img.bottom - 14, img.right - 12, img.bottom - 9}; Fill(b, 2.5f, C(0xFFFFFF, .2f)); FillAcc({b.left, b.top, b.left + (b.right - b.left) * P.progress / 100.f, b.bottom}, 2.5f); }
        if (mine && show < .98f) { D2D1_RECT_F d{img.right - 34, img.top + 8, img.right - 8, img.top + 34}; FillAcc(d, 13, 1 - show); Text(L"\xE73E", P.iconS, {d.left, d.top + 6, d.right, d.bottom}, C(0xFFFFFF, 1 - show), CENTER); }
        if (soc) { if (g.voted) FillAcc(v, 14, 1); else Fill(v, 14, C(0x0B1020, P.hot == up ? .92f : .68f)); Text(L"\xE8E1", P.iconS, {v.left + 8, v.top + 7, v.left + 26, v.bottom}, g.voted ? C(kOn) : C(0xFFFFFF), CENTER); Text(count, P.mid, {v.left + 28, v.top + 3, v.right, v.bottom}, g.voted ? C(kOn) : C(0xFFFFFF)); FocusRing(up, v, 14); }
        Text(g.title, P.mid, {x + 8, y + ch + 7, x + cw - 6, y + ch + 28}, C(kText)); float rw = 0; if (g.reviews) { auto m = L"★ " + Mean(g.stars); rw = Width(m, P.small_) + 8; Text(m, P.small_, {x + cw - 6 - rw, y + ch + 29, x + cw - 6, y + ch + 48}, C(0xF2C14E), RIGHT); } Text(Facts(g), P.small_, {x + 8, y + ch + 29, x + cw - 6 - rw, y + ch + 48}, C(kDim)); FocusRing(i, c, 14);
    }
    P.rt->PopAxisAlignedClip(); if (R == r) return;
    // La del elegido, a la derecha
    auto g = *pick; bool mine = Had(g); auto busy = Doing(g); D2D1_RECT_F s{R + 16, top - 3, r, bottom}; Box(s); float x = s.left + 16, w = s.right - s.left - 32, y = s.top + 16; D2D1_RECT_F img{x, y, x + w, y + w * 9 / 16}; Fill(img, 10, C(0xFFFFFF, .05f)); if (auto p = P.pics.find(g.id); p == P.pics.end()) Thumbs(g); else if (p->second) Picture(p->second, img, img, 10); Mini(L"\xE711", L"cierraficha", {img.right - 36, img.top + 6, img.right - 6, img.top + 36}, true, [] { P.pick.clear(); }); y = img.bottom + 14;
    Text(g.title, P.head, {x, y, x + w, y + 26}, C(kText)); Text(Tr(L"De ", L"By ") + g.author, P.body, {x, y + 26, x + w, y + 48}, C(kLabel)); y += 58;
    if (Social(g)) {
        float half = (w - 8) / 2; D2D1_RECT_F a{x, y, x + half, y + 36}, b{x + half + 8, y, x + w, y + 36}; int i = AddHit(a, [g] { Vote(g); }), j = AddHit(b, [g] { OpenTalk(g); }); P.hits[i].tip = Own(g) ? Tr(L"Votos de tu fondo", L"Votes for your wallpaper") : g.voted ? Tr(L"Quitar tu voto", L"Remove your vote") : Tr(L"Votar este fondo", L"Vote for this wallpaper"); P.hits[j].tip = Tr(L"Ver las reseñas y dejar la tuya", L"See the reviews and leave yours");
        if (g.voted) { FillAcc(a, 9, 1); if (P.hot == i) Fill(a, 9, C(0xFFFFFF, .12f)); } else Fill(a, 9, C(0xFFFFFF, P.hot == i ? .13f : .07f)); Fill(b, 9, C(0xFFFFFF, P.hot == j ? .13f : .07f)); auto votes = std::to_wstring(g.votes) + (g.votes == 1 ? Tr(L" voto", L" vote") : Tr(L" votos", L" votes")), note = g.reviews ? L"★ " + Mean(g.stars) + L" (" + std::to_wstring(g.reviews) + L")" : std::wstring(Tr(L"Opinar", L"Review")); float aw = Width(votes, P.mid) + 24, ax = (a.left + a.right - aw) / 2;
        Text(L"\xE8E1", P.iconS, {ax, y + 11, ax + 18, y + 36}, g.voted ? C(kOn) : C(kText), CENTER); Text(votes, P.mid, {ax + 24, y + 7, a.right, y + 36}, g.voted ? C(kOn) : C(kText)); Text(note, P.mid, {b.left, y + 7, b.right, y + 36}, g.reviews ? C(0xF2C14E) : C(kText), CENTER); FocusRing(i, a, 9); FocusRing(j, b, 9); y += 48;
    }
    auto line = [&](const wchar_t* a, const std::wstring& b) { if (y + 24 > s.bottom - 112) return; Text(a, P.body, {x, y, x + w * .42f, y + 22}, C(kDim)); Text(b, P.body, {x + w * .42f, y, x + w, y + 22}, C(kText), RIGHT); y += 25; };
    line(Tr(L"Tipo", L"Type"), KindName(g)); if (g.kind == L"video") line(Tr(L"Duración", L"Length"), std::to_wstring(g.seconds) + L" s" + (g.soundBytes ? Tr(L", con sonido", L", with sound") : L"")); if (g.kind != L"creado") line(Tr(L"Tamaño", L"Size"), std::to_wstring(g.w) + L" × " + std::to_wstring(g.h)); line(Tr(L"Pesa", L"Weight"), Weight(g.bytes + g.soundBytes)); line(Tr(L"Licencia", L"Licence"), g.license); line(Tr(L"Categorías", L"Categories"), TagsOf(g)); line(Tr(L"Publicado", L"Published"), g.date); if (g.used > 0) line(Tr(L"Descargas", L"Downloads"), std::to_wstring(g.used));
    y = s.bottom - 104; Button(mine ? L"\xE73E" : L"\xE896", !busy.empty() ? busy : mine ? Tr(L"Poner de fondo", L"Set as wallpaper") : Tr(L"Descargar y poner", L"Download and set"), {x, y, x + w, y + 42}, busy.empty(), [g] { Get(g); }); y += 50; D2D1_RECT_F b{x, y, x + w - 46, y + 38};
    if (!mine) Button(L"\xE8B7", Tr(L"Solo descargar", L"Download only"), b, false, [g] { Get(g, true); }); else if (g.kind == L"creado") Button(L"\xE70F", Tr(L"Abrir en el editor", L"Open in the editor"), b, false, [g] { EditWith(CfgIn(L"galeria", g.id)); }); else Button(L"\xE790", Tr(L"Crear a partir de él", L"Create from it"), b, false, [g] { EditWith(CfgIn(L"galeria", g.id)); }); Mini(L"\xE712", L"masficha", {b.right + 8, y, x + w, y + 38}, true, [g, b] { Choose(g); P.menuAt = {b.left, b.top - 38.f * P.menu.size() - 16}; });
}
static void Gallery(float slide) {
    switch (G.view) {
    case G_IN: InPage(slide); break; case G_JOIN: JoinPage(slide); break; case G_LOST: LostPage(slide); break; case G_CODE: CodePage(slide); break; case G_ME: MePage(slide); break; case G_SURE: SurePage(slide); break; case G_TWO: TwoPage(slide); break; case G_SPARE: SparePage(slide); break;
    case G_MINE: MinePage(slide); break; case G_EDIT: EditPage(slide); break; case G_TALK: TalkPage(slide); break; case G_REPORT: ReportPage(slide); break; case G_QUEUE: QueuePage(slide); break; default: Shop(slide);
    }
}

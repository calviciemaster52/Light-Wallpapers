// Lo que se hace con los fondos de la gente: votar, reseñar, denunciar, los propios y la revisión. La incluye galeria.h.
static struct {
    Shared item; std::vector<Shared> mine; std::vector<Review> said; Queue q; int page = 0, stars = 0, why = -1, gen = 0; bool more = false, busy = false, review = false, loaded = false; std::wstring what, about, fail;      // item: del que se habla o el que se cambia. what, about: qué se denuncia, y su nombre; review: es una reseña
} Ls;
static void Patch(const std::wstring& id, const std::function<void(Shared&)>& fn) { for (auto l : {&Sh.cloud, &P.shop, &Ls.mine}) for (auto& g : *l) if (g.id == id) fn(g); if (Ls.item.id == id) fn(Ls.item); Repaint(); }
static void Gone(const std::wstring& id) { for (auto l : {&Sh.base, &Sh.cloud, &P.shop, &Ls.mine, &Ls.q.items}) l->erase(std::remove_if(l->begin(), l->end(), [&](auto& g) { return g.id == id; }), l->end()); if (P.pick == id) P.pick.clear(); Repaint(); }
static std::wstring Mean(float v) { wchar_t t[16]; swprintf_s(t, L"%.1f", v); if (Spanish()) for (auto& c : t) if (c == L'.') c = L','; return t; }
static const wchar_t* StarsSaid(int n) { static const wchar_t* const names[] = {Tr(L"1 estrella", L"1 star"), Tr(L"2 estrellas", L"2 stars"), Tr(L"3 estrellas", L"3 stars"), Tr(L"4 estrellas", L"4 stars"), Tr(L"5 estrellas", L"5 stars")}; return names[std::clamp(n, 1, 5) - 1]; }
static void Stars(int n, float x, float y, IDWriteTextFormat* f) {      // se pintan con dibujos y se leen con palabras
    D2D1_RECT_F b{x, y, x + 180, y + 30}; bool mute = P.ghost; P.ghost = true; Text(std::wstring(n, L'\xE735') + std::wstring(5 - n, L'\xE734'), f, b, C(0xF2C14E)); P.ghost = mute; if (n) Hear(b, StarsSaid(n), LEFT);
}
static void Vote(const Shared& g) {
    if (Own(g)) { Say(Tr(L"No puedes votar lo tuyo.", L"You can't vote for your own.")); return; }
    Need([id = g.id, was = g.voted] {
        if (Sh.voting == id) return; Sh.voting = id; bool up = !was; Patch(id, [up](Shared& s) { s.voted = up; s.votes = std::max(0, s.votes + (up ? 1 : -1)); }); auto f = std::make_shared<Fault>(); auto n = std::make_shared<int>(0);      // se ve al momento; si el servidor dice que no, se deshace
        Away([=] { *f = CloudVote(id, up, *n); }, [=] { Sh.voting.clear(); Patch(id, [&](Shared& s) { s.voted = *f ? !up : up; s.votes = *f ? std::max(0, s.votes - (up ? 1 : -1)) : *n; }); if (*f) Failed_(*f); });
    });
}

// ---------- Reseñas ----------
static void LoadTalk(bool next) {
    if (next && (Ls.busy || !Ls.more)) return; int gen = ++Ls.gen, page = next ? Ls.page + 1 : 1; Ls.busy = true; if (!next) { Ls.said.clear(); Ls.more = false; } Ls.fail.clear(); auto out = std::make_shared<std::vector<Review>>(); auto more = std::make_shared<bool>(false); auto f = std::make_shared<Fault>();
    Away([=, id = Ls.item.id] { *f = CloudReviews(id, page, *out, *more); }, [=] { if (gen != Ls.gen) return; Ls.busy = false; if (*f) { Ls.fail = FaultSaid(*f); return; } Ls.page = page; Ls.more = *more; for (auto& r : *out) if (std::none_of(Ls.said.begin(), Ls.said.end(), [&](auto& o) { return o.id == r.id; })) Ls.said.push_back(r); });
}
static void OpenTalk(const Shared& g) { Ls.item = g; Ls.stars = g.myStars; P.field[L"#resena"] = g.myText; Show_(G_TALK); LoadTalk(false); }
static void SendTalk() {
    EndEdit(true); if (!Ls.stars) { Error_(Tr(L"Elige de una a cinco estrellas.", L"Choose one to five stars.")); return; }
    Need([] { auto id = Ls.item.id, text = P.field[L"#resena"]; int n = Ls.stars, had = Ls.item.myStars; Ask_([=] { return CloudReview(id, n, text); }, [=] { Patch(id, [=](Shared& s) { float all = s.stars * s.reviews - (had ? had : 0) + n; if (!had) s.reviews++; s.stars = s.reviews ? all / s.reviews : 0; s.myStars = n; s.myText = text; }); LoadTalk(false); Say(Tr(L"Reseña publicada. ¡Gracias!", L"Review published. Thank you!")); }); });
}
static void DropTalk() {
    if (Prompt(Tr(L"Borrar tu reseña", L"Delete your review"), Tr(L"Se borran tus estrellas y tu texto.", L"Your stars and your text are deleted."), {Tr(L"Borrar", L"Delete"), Tr(L"Cancelar", L"Cancel")})) return; auto id = Ls.item.id; int had = Ls.item.myStars;
    Ask_([id] { return CloudReview(id, 0, L""); }, [=] { Patch(id, [=](Shared& s) { float all = s.stars * s.reviews - had; s.reviews = std::max(0, s.reviews - 1); s.stars = s.reviews ? all / s.reviews : 0; s.myStars = 0; s.myText.clear(); }); Ls.stars = 0; P.field[L"#resena"].clear(); LoadTalk(false); Say(Tr(L"Reseña borrada.", L"Review deleted.")); });
}
static void OpenReport(const std::wstring& id, bool review, const std::wstring& about) { Need([=] { int from = G.view; Ls.what = id; Ls.review = review; Ls.about = about; Ls.why = -1; P.field[L"#denuncia"].clear(); Show_(G_REPORT); G.back = from; }); }
static void Small(const wchar_t* icon, const wchar_t* tip, const std::wstring& key, D2D1_RECT_F b, std::function<void()> act, UINT tint = 0) {      // un botón de solo icono que se repite en cada fila
    int i = AddHit(b, std::move(act)); P.hits[i].tip = tip; Fill(b, 8, C(0xFFFFFF, .05f + .09f * To(L"fila" + key, P.hot == i ? 1.f : 0.f))); Text(icon, P.iconS, {b.left, (b.top + b.bottom) / 2 - 7, b.right, b.bottom}, C(tint ? tint : kLabel), CENTER); FocusRing(i, b, 8);
}
static void Face_(const Shared& g, D2D1_RECT_F img, float rad) { Fill(img, rad, C(0xFFFFFF, .05f)); if (g.state == L"rechazado") { Text(L"\xE783", P.icon, {img.left, (img.top + img.bottom) / 2 - 12, img.right, img.bottom}, C(kDim), CENTER); return; } if (auto p = P.pics.find(g.id); p == P.pics.end()) Thumbs(g); else if (p->second) Picture(p->second, img, img, rad); }      // su miniatura
static void TalkPage(float slide) {
    Leaf_(Tr(L"Reseñas", L"Reviews"), Ls.item.title.c_str(), 720, slide, false, [](Pen& q) {
        auto& g = Ls.item; auto card = [&](float h) { Box({q.x, q.y, q.x + q.w, q.y + h}); Pen p{q.x + 24, q.w - 48, q.y + 18}; q.y += h + 14; return p; };
        { Pen p = card(112); D2D1_RECT_F img{p.x, p.y, p.x + 135, p.y + 76}; Face_(g, img, 9); float x = img.right + 20; if (g.reviews) { auto m = Mean(g.stars); float w = Width(m, P.title); Text(m, P.title, {x, p.y + 4, x + w + 4, p.y + 40}, C(kText)); Stars(std::clamp(int(g.stars + .5f), 0, 5), x + w + 14, p.y + 13, P.icon); } else Text(Tr(L"Sin reseñas todavía", L"No reviews yet"), P.head, {x, p.y + 8, p.x + p.w, p.y + 36}, C(kText));
          Text(std::to_wstring(g.reviews) + (g.reviews == 1 ? Tr(L" reseña · ", L" review · ") : Tr(L" reseñas · ", L" reviews · ")) + std::to_wstring(g.votes) + (g.votes == 1 ? Tr(L" voto · de ", L" vote · by ") : Tr(L" votos · de ", L" votes · by ")) + g.author, P.body, {x, p.y + 46, p.x + p.w, p.y + 68}, C(kDim)); }
        if (!Own(g)) {
            static float tall = 300; Box({q.x, q.y, q.x + q.w, q.y + tall}); Pen p{q.x + 24, q.w - 48, q.y + 18}; Text(g.myStars ? Tr(L"Tu reseña", L"Your review") : Tr(L"Da tu opinión", L"Leave a review"), P.head, {p.x, p.y, p.x + 300, p.y + 26}, C(kText)); p.y += 32;
            static int over = 0; int now = 0; for (int k = 0; k < 5; k++) { D2D1_RECT_F b{p.x + k * 40, p.y, p.x + k * 40 + 38, p.y + 38}; int i = AddHit(b, [k] { Ls.stars = k + 1; G.error.clear(); }); P.hits[i].tip = StarsSaid(k + 1); if (P.hot == i) now = k + 1; bool on = k < (over ? over : Ls.stars); Text(on ? L"\xE735" : L"\xE734", P.iconL, {b.left, b.top + 5, b.right, b.bottom + 4}, on ? C(0xF2C14E) : C(kLabel), CENTER); FocusRing(i, b, 8); } if (now != over) { over = now; P.moving = true; } p.y += 50;
            Area(p, L"#resena", Tr(L"Qué te ha parecido (opcional)", L"What you thought of it (optional)"), Tr(L"Hasta 500 letras, sin enlaces", L"Up to 500 letters, no links"), 92); Oops(p); float half = (p.w - 10) / 2; Button(L"\xE724", g.myStars ? Tr(L"Cambiar la reseña", L"Update the review") : Tr(L"Publicar la reseña", L"Publish the review"), {p.x + p.w - half, p.y, p.x + p.w, p.y + 42}, true, SendTalk); if (g.myStars) Button(L"\xE74D", Tr(L"Borrarla", L"Delete it"), {p.x, p.y, p.x + half, p.y + 42}, false, DropTalk); p.y += 60; if (std::abs(p.y - q.y - tall) > .5f) { tall = p.y - q.y; P.moving = true; } q.y += tall + 14;
        }
        for (auto& r : Ls.said) {
            float x = q.x + 24, w = q.w - 48, th = r.text.empty() ? 0 : Tall(r.text, P.wrap, w - 52) + 6, h = 62 + th; Box({q.x, q.y, q.x + q.w, q.y + h}); Avatar(r.photo, r.author, x, q.y + 13, 36, P.mid); Text(r.author, P.mid, {x + 52, q.y + 11, x + w - 150, q.y + 32}, C(kText)); Stars(r.stars, x + 52, q.y + 35, P.iconS); Text(r.date, P.body, {x + 150, q.y + 31, x + w - 50, q.y + 53}, C(kDim));
            if (!(G.in && r.user == CloudUser())) Small(L"\xE7C1", Tr(L"Denunciar la reseña", L"Report the review"), r.id, {x + w - 32, q.y + 14, x + w, q.y + 46}, [id = r.id, by = r.author] { OpenReport(id, true, Tr(L"La reseña de ", L"The review by ") + by); }); if (th > 0) Text(r.text, P.wrap, {x + 52, q.y + 56, x + w, q.y + h}, C(kText, .9f)); q.y += h + 10;
        }
        if (Ls.busy) Para(q, Tr(L"Cargando reseñas…", L"Loading reviews…"), C(kDim)); else if (!Ls.fail.empty()) { Para(q, Ls.fail, C(kDim)); Button(L"\xE72C", Tr(L"Reintentar", L"Try again"), {q.x, q.y, q.x + 170, q.y + 40}, false, [] { LoadTalk(false); }); q.y += 52; } else if (Ls.more) { Button(L"\xE70D", Tr(L"Ver más reseñas", L"See more reviews"), {q.x, q.y, q.x + q.w, q.y + 40}, false, [] { LoadTalk(true); }); q.y += 52; } else if (Ls.said.empty() && Own(g)) Para(q, Tr(L"Cuando alguien opine, lo verás aquí.", L"When someone leaves a review, you will see it here."), C(kDim));
    });
}
static void ReportPage(float slide) {
    Leaf_(Tr(L"Denunciar", L"Report"), Ls.about.c_str(), 560, slide, true, [](Pen& p) {
        static const wchar_t* const why[][2] = {{Tr(L"Derechos: usa algo sin permiso", L"Rights: uses something without permission"), Tr(L"Derechos de autor, una marca o la imagen de alguien", L"Copyright, a brand or someone's likeness")}, {Tr(L"Es inapropiado", L"It is inappropriate"), Tr(L"Sexual, violento, de odio o ilegal", L"Sexual, violent, hateful or illegal")}, {Tr(L"Engaña", L"It is misleading"), Tr(L"No es lo que dice, o es publicidad", L"It is not what it says, or it is advertising")}, {Tr(L"Otra cosa", L"Something else"), Tr(L"Cuéntalo abajo", L"Tell us below")}};
        for (int k = 0; k < 4; k++) { D2D1_RECT_F b{p.x - 8, p.y, p.x + p.w + 8, p.y + 54}; int i = AddHit(b, [k] { Ls.why = k; G.error.clear(); }); float on = To(L"motivo" + std::to_wstring(k), Ls.why == k ? 1.f : 0.f); Fill(b, 10, C(0xFFFFFF, .03f + (P.hot == i ? .05f : 0))); if (on > .02f) Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 10, C(kAcc, on), 1.6f); D2D1_RECT_F o{p.x + 6, p.y + 18, p.x + 24, p.y + 36}; Stroke(o, 9, C(0xFFFFFF, .35f), 1.4f); if (on > .02f) FillAcc({o.left + 4, o.top + 4, o.right - 4, o.bottom - 4}, 5, on); Text(why[k][0], P.mid, {p.x + 38, p.y + 7, p.x + p.w, p.y + 28}, C(kText)); Text(why[k][1], P.body, {p.x + 38, p.y + 27, p.x + p.w, p.y + 49}, C(kDim)); FocusRing(i, b, 10); p.y += 60; } p.y += 6;
        Area(p, L"#denuncia", Tr(L"Explícalo (opcional)", L"Explain it (optional)"), Tr(L"Cuanto más concreto, antes se resuelve", L"The more specific, the sooner it is solved"), 92); Oops(p);
        Main(p, L"\xE7C1", Tr(L"Enviar la denuncia", L"Send the report"), [] { EndEdit(true); if (Ls.why < 0) { Error_(Tr(L"Elige un motivo.", L"Choose a reason.")); return; } auto text = P.field[L"#denuncia"]; if (Ls.why == 3 && text.size() < 5) { Error_(Tr(L"Cuenta qué pasa.", L"Tell us what is wrong."), L"#denuncia"); return; } Ask_([id = Ls.what, r = Ls.review, k = Ls.why, text] { return CloudReport(id, r, k, text); }, [] { Show_(G.back); Say(Tr(L"Gracias. Lo revisará una persona.", L"Thank you. A person will check it.")); }); });
        Para(p, Tr(L"Quien lo subió no sabrá que has sido tú.", L"Whoever uploaded it won't know it was you."), C(kDim), 8);
    });
}

// ---------- Los fondos propios ----------
static void LoadMine() { Ls.busy = true; Ls.fail.clear(); int gen = ++Ls.gen; auto out = std::make_shared<std::vector<Shared>>(); auto f = std::make_shared<Fault>(); Away([=] { *f = CloudMine(*out); }, [=] { if (gen != Ls.gen) return; Ls.busy = false; Ls.loaded = true; if (f->code == "sesion") { Failed_(*f); return; } if (*f) Ls.fail = FaultSaid(*f); else Ls.mine = *out; }); }
static void OpenMine() { Need([] { Ls.loaded = false; Ls.mine.clear(); Show_(G_MINE); LoadMine(); }); }
static void DropMine(const Shared& g) {
    if (Prompt(Tr(L"Retirar de la galería", L"Remove from the gallery"), Tr(L"¿Retirar «", L"Remove \"") + g.title + Tr(L"»?\nSe borra de la galería con sus votos y reseñas. Quien ya lo tenga lo conserva, y en tu PC sigue igual.", L"\"?\nIt is deleted from the gallery with its votes and reviews. Anyone who has it keeps it, and it stays on your PC."), {Tr(L"Retirar", L"Remove"), Tr(L"Cancelar", L"Cancel")})) return;
    auto f = std::make_shared<Fault>(); Say(Tr(L"Retirándolo…", L"Removing it…")); Away([f, id = g.id] { *f = CloudDrop(id); }, [f, id = g.id] { if (*f) { Failed_(*f); return; } Gone(id); Say(Tr(L"Retirado.", L"Removed.")); });
}
static void OpenEdit(const Shared& g) { Ls.item = g; P.field[L"#nuevo"] = g.title; P.giveTag = 0; for (int k = 0; k < (int)std::size(kTags); k++) if (Tagged(g, k)) P.giveTag |= 1 << k; Show_(G_EDIT); }
static std::pair<const wchar_t*, UINT> StateSaid(const Shared& g) { return g.state == L"revision" ? std::pair{Tr(L"Esperando revisión", L"Waiting for review"), UINT(0xF2C14E)} : g.state == L"oculto" ? std::pair{Tr(L"Oculto por denuncias, en revisión", L"Hidden after reports, under review"), UINT(0xF2C14E)} : g.state == L"rechazado" ? std::pair{Tr(L"Rechazado", L"Rejected"), UINT(kRed)} : std::pair{Tr(L"Publicado", L"Published"), UINT(kGreen)}; }
static void MinePage(float slide) {
    Leaf_(Tr(L"Mis fondos", L"My wallpapers"), Tr(L"Los que has compartido, y cómo van", L"The ones you have shared, and how they are doing"), 820, slide, false, [](Pen& q) {
        if (Ls.busy && !Ls.loaded) { Para(q, Tr(L"Cargando…", L"Loading…"), C(kDim)); return; } if (!Ls.fail.empty()) { Para(q, Ls.fail, C(kDim)); Button(L"\xE72C", Tr(L"Reintentar", L"Try again"), {q.x, q.y, q.x + 170, q.y + 40}, false, LoadMine); q.y += 52; return; }
        if (Ls.mine.empty()) Para(q, Tr(L"Todavía no has compartido ninguno. Vuelve a la galería y pulsa «Compartir uno».", L"You haven't shared any yet. Go back to the gallery and press Share one."), C(kDim));
        for (auto& g : Ls.mine) {
            auto [said, tint] = StateSaid(g); std::wstring why = g.state == L"publicado" || g.reason.empty() ? L"" : Tr(L"Motivo: ", L"Reason: ") + g.reason; float x = q.x + 14, tx = x + 156, end = q.x + q.w - 14 - 3 * 42, wh = why.empty() ? 0 : Tall(why, P.wrap, end - tx) + 4, h = std::max(104.f, 82 + wh); Box({q.x, q.y, q.x + q.w, q.y + h}); Face_(g, {x, q.y + 14, x + 136, q.y + 90}, 9);
            Text(g.title, P.mid, {tx, q.y + 13, end, q.y + 35}, C(kText)); Fill({tx, q.y + 43, tx + 8, q.y + 51}, 4, C(tint)); Text(said, P.body, {tx + 15, q.y + 36, end, q.y + 58}, C(kText, .9f)); if (why.empty() || g.state == L"oculto") Text(std::to_wstring(g.votes) + (g.votes == 1 ? Tr(L" voto", L" vote") : Tr(L" votos", L" votes")) + (g.reviews ? L" · ★ " + Mean(g.stars) + L" (" + std::to_wstring(g.reviews) + L")" : std::wstring()) + L" · " + g.date, P.body, {tx, q.y + 58, end, q.y + 80}, C(kDim)); if (wh > 0) Text(why, P.wrap, {tx, q.y + (g.state == L"oculto" ? 80.f : 60.f), end, q.y + h}, C(kDim));
            float bx = q.x + q.w - 14 - 36, by = q.y + 34; auto put = [&](const wchar_t* icon, const wchar_t* tip, const wchar_t* key, std::function<void()> act) { Small(icon, tip, key + g.id, {bx, by, bx + 36, by + 36}, std::move(act)); bx -= 42; }; put(L"\xE74D", Tr(L"Retirar de la galería", L"Remove from the gallery"), L"q", [g] { DropMine(g); }); if (g.state != L"rechazado") { put(L"\xE70F", Tr(L"Cambiar el título o las categorías", L"Change the title or the categories"), L"e", [g] { OpenEdit(g); }); if (g.state == L"publicado") put(L"\xE8BD", Tr(L"Ver las reseñas", L"See the reviews"), L"r", [g] { OpenTalk(g); G.back = G_MINE; }); } q.y += h + 10;
        }
    });
}
static void EditPage(float slide) {
    Leaf_(Tr(L"Cambiar los datos", L"Change the details"), Ls.item.title.c_str(), 620, slide, true, [](Pen& p) {
        Entry(p, L"#nuevo", Tr(L"Título", L"Title"), Tr(L"Ponle un nombre", L"Give it a name"), nullptr); Cue(p, Tr(L"Categorías, hasta tres", L"Categories, up to three")); p.y = Tags(p.x, p.y, p.w, L"cambia") + 4; Oops(p);
        Main(p, L"\xE74E", Tr(L"Guardar", L"Save"), [] { EndEdit(true); auto t = P.field[L"#nuevo"], tags = GivenTags(); if (t.find_first_not_of(L' ') == t.npos) { Error_(Tr(L"Falta el título.", L"The title is missing."), L"#nuevo"); return; } auto id = Ls.item.id; Ask_([=] { return CloudEdit(id, t, tags); }, [=] { Patch(id, [&](Shared& s) { s.title = t; s.tag = tags; }); Show_(G_MINE); Say(Tr(L"Guardado.", L"Saved.")); }); });
    });
}

// ---------- La revisión: solo para quien administra ----------
static void LoadQueue() { Ls.busy = true; Ls.fail.clear(); int gen = ++Ls.gen; auto q = std::make_shared<Queue>(); auto f = std::make_shared<Fault>(); Away([=] { *f = CloudQueue(*q); }, [=] { if (gen != Ls.gen) return; Ls.busy = false; if (*f) Ls.fail = FaultSaid(*f); else Ls.q = *q; }); }
static void OpenQueue() { Ls.q = {}; Show_(G_QUEUE); LoadQueue(); }
static void Judge(const std::wstring& id, bool review, bool good, const std::wstring& why) { auto f = std::make_shared<Fault>(); Away([=] { *f = CloudJudge(id, review, good, why); }, [=] { if (*f) { Failed_(*f); return; } auto& q = Ls.q; q.items.erase(std::remove_if(q.items.begin(), q.items.end(), [&](auto& g) { return !review && g.id == id; }), q.items.end()); q.reviews.erase(std::remove_if(q.reviews.begin(), q.reviews.end(), [&](auto& r) { return review && r.id == id; }), q.reviews.end()); Say(good ? Tr(L"Publicado.", L"Published.") : review ? Tr(L"Borrada.", L"Deleted.") : Tr(L"Rechazado.", L"Rejected.")); Seek_(false); }); }
static void Ban(const std::wstring& user) { if (Prompt(Tr(L"Bloquear la cuenta", L"Block the account"), L"@" + user + Tr(L" no podrá entrar, subir, votar ni opinar.", L" won't be able to sign in, upload, vote or review."), {Tr(L"Bloquear", L"Block"), Tr(L"Cancelar", L"Cancel")})) return; auto f = std::make_shared<Fault>(); Away([=] { *f = CloudBan(user, true); }, [=] { if (*f) Failed_(*f); else { Say(Tr(L"Cuenta bloqueada.", L"Account blocked.")); LoadQueue(); } }); }
static void Get(const Shared& g, bool quiet);
static void QueuePage(float slide) {
    Leaf_(Tr(L"Revisar", L"Review queue"), Tr(L"Lo nuevo no se ve hasta que lo apruebes. Lo denunciado se oculta solo con tres denuncias.", L"New items stay hidden until you approve them. Reported ones are hidden after three reports."), 860, slide, false, [](Pen& q) {
        if (Ls.busy) { Para(q, Tr(L"Cargando…", L"Loading…"), C(kDim)); return; } if (!Ls.fail.empty()) { Para(q, Ls.fail, C(kDim)); Button(L"\xE72C", Tr(L"Reintentar", L"Try again"), {q.x, q.y, q.x + 170, q.y + 40}, false, LoadQueue); q.y += 52; return; } if (Ls.q.items.empty() && Ls.q.reviews.empty()) { Para(q, Tr(L"No hay nada que revisar.", L"There is nothing to review."), C(kDim)); return; }
        auto keys = [](float x, float y, const std::wstring& key, std::vector<std::tuple<const wchar_t*, const wchar_t*, std::function<void()>>> all) { int n = 0; for (auto& [icon, tip, act] : all) if (act) { Small(icon, tip, std::to_wstring(n++) + key, {x, y, x + 36, y + 36}, act); x += 42; } };
        for (auto& g : Ls.q.items) {
            float x = q.x + 14, tx = x + 196, end = q.x + q.w - 14; std::wstring why = g.reason.empty() ? L"" : Tr(L"Denuncias: ", L"Reports: ") + g.reason; float wh = why.empty() ? 0 : Tall(why, P.wrap, end - tx - 180) + 4, h = std::max(127.f, 86 + wh); Box({q.x, q.y, q.x + q.w, q.y + h}); Face_(g, {x, q.y + 14, x + 176, q.y + 113}, 9); Text(g.title, P.mid, {tx, q.y + 13, end - 180, q.y + 35}, C(kText)); Text(g.author + (g.user.empty() ? L"" : L" (@" + g.user + L")"), P.body, {tx, q.y + 36, end - 180, q.y + 58}, C(kLabel)); Text(std::wstring(KindName(g)) + L" · " + TagsOf(g) + L" · " + g.date, P.body, {tx, q.y + 58, end - 180, q.y + 80}, C(kDim)); if (wh > 0) Text(why, P.wrap, {tx, q.y + 82, end - 180, q.y + h}, C(0xF2C14E));
            keys(end - 4 * 42 + 6, q.y + 42, g.id, {{L"\xE73E", Tr(L"Aprobar y publicar", L"Approve and publish"), [id = g.id] { Judge(id, false, true, L""); }}, {L"\xE711", Tr(L"Rechazar", L"Reject"), [id = g.id] { P.menu.clear(); static const wchar_t* const r[] = {Tr(L"Parece de otra persona o marca", L"It looks like someone else's or a brand's"), Tr(L"Contenido que no se admite", L"Content that is not allowed"), Tr(L"El título o las categorías no corresponden", L"The title or the categories don't match"), Tr(L"Calidad demasiado baja", L"Quality is too low")}; for (auto t : r) P.menu.push_back({L"\xE711", t, [id, t] { Judge(id, false, false, t); }}); ShowMenu(); }}, {L"\xE896", Tr(L"Descargarlo para verlo", L"Download it to see it"), [g] { Get(g, true); }}, {L"\xE8F8", Tr(L"Bloquear a quien lo subió", L"Block whoever uploaded it"), g.user.empty() ? std::function<void()>() : [u = g.user] { Ban(u); }}}); q.y += h + 10;
        }
        for (auto& r : Ls.q.reviews) {
            float x = q.x + 24, w = q.w - 48 - 150, th = r.text.empty() ? 0 : Tall(r.text, P.wrap, w) + 6, h = std::max(64.f, 60 + th); Box({q.x, q.y, q.x + q.w, q.y + h}); Text(Tr(L"Reseña de ", L"Review by ") + r.author + (r.user.empty() ? L"" : L" (@" + r.user + L")"), P.mid, {x, q.y + 11, x + w, q.y + 32}, C(kText)); Stars(r.stars, x, q.y + 35, P.iconS); Text(r.date, P.body, {x + 98, q.y + 31, x + w, q.y + 53}, C(kDim)); if (th > 0) Text(r.text, P.wrap, {x, q.y + 54, x + w, q.y + h}, C(kText, .9f));
            keys(q.x + q.w - 14 - 3 * 42 + 6, q.y + 14, L"r" + r.id, {{L"\xE73E", Tr(L"Dejarla publicada", L"Keep it published"), [id = r.id] { Judge(id, true, true, L""); }}, {L"\xE74D", Tr(L"Borrarla", L"Delete it"), [id = r.id] { Judge(id, true, false, L""); }}, {L"\xE8F8", Tr(L"Bloquear a quien la escribió", L"Block whoever wrote it"), r.user.empty() ? std::function<void()>() : [u = r.user] { Ban(u); }}}); q.y += h + 10;
        }
    });
}

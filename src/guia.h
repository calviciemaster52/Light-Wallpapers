// Guías paso a paso: se oscurece la ventana, se ilumina el botón de verdad y se espera a que se pulse. Es parte de panel.cpp.
// El botón se busca por lo que lleva escrito (los mismos textos que oye un lector de pantalla), así que moverlo de sitio no rompe la guía. Si no aparece,
// la ventana no se bloquea: se ve solo la explicación. «Siguiente» y Escape funcionan siempre.
static struct { int on = -1, at = 0; bool hit = false, seen = false; D2D1_RECT_F src{}, hole{}; std::wstring was; size_t had = 0, undo = 0, acts = 0; } Gu;
struct Step { const wchar_t *target, *targetEn, *es, *en; bool (*done)(); };      // sin «done»: se da por hecho al pulsar lo iluminado
struct Guide { const wchar_t *icon, *es, *en, *more; std::vector<Step> steps; bool studio = false; bool easy = false; };      // studio: las de Light Creator
static const std::vector<Guide>& Guides() {
    static const auto added = [] { return P.items.size() > Gu.had; }; static const auto another = [] { return P.current != Gu.was; }; static const auto edited = [] { return Z.undo.size() > Gu.undo; }; static const auto drawn = [] { return E.undo.size() > Gu.undo; }; static const auto more = [] { return !Sheet && E.c.layers.size() > Gu.had; };
    static const std::vector<Guide> g = {
        {L"\xE91B", L"Pon tu primer fondo", L"Set your first wallpaper", L"empezar elegir primero start first", {
            {L"Galería", L"Gallery", L"Aquí hay fondos ya hechos y gratis. Pulsa «Galería».", L"Ready-made wallpapers live here, for free. Press \"Gallery\".", [] { return P.page == PAGE_GALLERY; }},
            {nullptr, nullptr, L"Pulsa el que más te guste. Con la rueda del ratón verás más. Se pone solo.", L"Press the one you like best. Scroll with the wheel to see more. It is set by itself.", another},
            {L"Inicio", L"Home", L"¡Puesto! Pulsa «Inicio» para verlo en grande.", L"Done! Press \"Home\" to see it large.", [] { return P.page == PAGE_HOME; }},
            {nullptr, nullptr, L"Ya está. Puedes cerrar esta ventana: el fondo sigue. Para volver, usa el icono que hay junto al reloj.", L"That's it. You can close this window: the wallpaper stays. To come back, use the icon next to the clock.", nullptr}}},
        {L"\xE8B9", L"Usa un vídeo o una foto tuya", L"Use your own video or photo", L"añadir subir imagen archivo add upload", {
            {L"Inicio", L"Home", L"Tus fondos están en «Inicio». Púlsalo.", L"Your wallpapers are in \"Home\". Press it.", [] { return P.page == PAGE_HOME; }},
            {L"Añadir", L"Add", L"Pulsa «Añadir» y elige un vídeo o una foto. También puedes arrastrarlo hasta esta ventana.", L"Press \"Add\" and choose a video or a photo. You can also drop it onto this window.", added},
            {nullptr, nullptr, L"¡Listo! Tu archivo original no se toca. Con clic derecho en un fondo verás todo lo que puedes hacer con él.", L"Done! Your original file is not touched. Right-click a wallpaper to see everything you can do with it.", nullptr}}},
        {L"\xE771", L"Cambia los colores de tu fondo", L"Change the colours of your wallpaper", L"personalizar efectos editar filtro customise effects edit", {
            {L"Personalizar", L"Customise", L"Pulsa «Personalizar». El fondo original nunca se toca.", L"Press \"Customise\". The original wallpaper is never touched.", [] { return P.page == PAGE_EFFECTS; }},
            {L"Color", L"Colour", L"A la derecha hay seis pestañas. Pulsa «Color».", L"There are six tabs on the right. Press \"Colour\".", [] { return Z.tab == 1; }},
            {nullptr, nullptr, L"Pulsa uno de los ambientes, o arrastra un deslizador. Lo ves al momento.", L"Press one of the moods, or drag a slider. You see it at once.", edited},
            {L"Encima", L"On top", L"Aquí se pone un reloj, nieve o texto sobre el fondo. Pulsa «Encima».", L"This puts a clock, snow or text over the wallpaper. Press \"On top\".", [] { return Z.tab == 3; }},
            {nullptr, nullptr, L"Todo se guarda solo. Si algo no te gusta, Ctrl+Z lo deshace.", L"Everything saves by itself. If you don't like something, Ctrl+Z undoes it.", nullptr}}},
        {L"\xE790", L"Crea un fondo desde cero", L"Create a wallpaper from scratch", L"hacer inventar light creator make new", {
            {L"Crear", L"Create", L"Pulsa «Crear».", L"Press \"Create\".", [] { return P.page == PAGE_CREATE; }},
            {nullptr, nullptr, L"Lo más fácil es empezar con una idea: pulsa cualquiera de abajo y se abre en Light Creator, lista para cambiarla.", L"The easiest way is to start from an idea: press any of those below and it opens in Light Creator, ready to change.", nullptr}}},
        {L"\xE8D6", L"Que se mueva con tu música", L"Make it move with your music", L"sonido cancion ritmo spotify sound song", {
            {L"Personalizar", L"Customise", L"Pulsa «Personalizar».", L"Press \"Customise\".", [] { return P.page == PAGE_EFFECTS; }},
            {L"Sonido", L"Sound", L"Pulsa la pestaña «Sonido».", L"Press the \"Sound\" tab.", [] { return Z.tab == 4; }},
            {L"Abajo", L"Bottom", L"Pulsa «Abajo» para poner unas barras que bailan con lo que suene en el PC.", L"Press \"Bottom\" to add bars that dance to whatever the PC is playing.", [] { return CfgInt(L"barras", 0) != 0; }},
            {nullptr, nullptr, L"Pon música y míralas. No se usa el micrófono ni se graba nada.", L"Play some music and watch them. No microphone is used and nothing is recorded.", nullptr}}},
        {L"\xEC0A", L"Que gaste lo mínimo", L"Use as little as possible", L"ahorro rendimiento bateria lento saver performance battery slow", {
            {L"Ajustes", L"Settings", L"Pulsa «Ajustes».", L"Press \"Settings\".", [] { return P.page == PAGE_SETTINGS; }},
            {L"Rendimiento", L"Performance", L"Pulsa «Rendimiento».", L"Press \"Performance\".", [] { return P.part == 1; }},
            {L"Ahorro", L"Saver", L"«Ahorro» lo ajusta todo de una vez. Púlsalo.", L"\"Saver\" sets everything at once. Press it.", [] { return Profile() == 0; }},
            {nullptr, nullptr, L"Hecho. Además, el fondo se para solo cuando juegas o cuando una ventana lo tapa.", L"Done. The wallpaper also stops by itself while you play or when a window covers it.", nullptr}}},
        {L"\xE895", L"Un fondo distinto cada día", L"A different wallpaper every day", L"cambiar automatico rotar solo change rotate automatic", {
            {L"Ajustes", L"Settings", L"Pulsa «Ajustes».", L"Press \"Settings\".", [] { return P.page == PAGE_SETTINGS; }},
            {L"Fondo", L"Wallpaper", L"Pulsa «Fondo».", L"Press \"Wallpaper\".", [] { return P.part == 0; }},
            {L"1 día", L"1 day", L"Elige cada cuánto cambia. Por ejemplo, «1 día».", L"Choose how often it changes. For example, \"1 day\".", [] { return CfgInt(L"rotar", 0) != 0; }},
            {nullptr, nullptr, L"Listo. Irá pasando por tus favoritos: la estrella de cada fondo lo añade.", L"Done. It goes through your favourites: the star on each wallpaper adds it.", nullptr}}},
        {L"\xE945", L"Light Creator en un minuto", L"Light Creator in one minute", L"", {
            {L"Fondo animado", L"Animated backdrop", L"Esto es el modo fácil: a la izquierda pones cosas y a la derecha las cambias. Pulsa «Fondo animado».", L"This is easy mode: add things on the left, change them on the right. Press \"Animated backdrop\".", [] { return EasyShelf >= 0; }},
            {nullptr, nullptr, L"Elige el que más te guste. Se ve al momento en el centro.", L"Pick the one you like best. It shows in the middle at once.", more},
            {L"Mejorar solo", L"Improve it", L"Este botón hace el trabajo fino por ti: luz, profundidad y que todo se lea bien. Púlsalo.", L"This button does the fine work for you: light, depth and readable text. Press it.", nullptr},
            {L"Otras versiones", L"Other versions", L"¿Otros colores? Pulsa «Otras versiones» y elige entre nueve.", L"Other colours? Press \"Other versions\" and choose from nine.", [] { return bool(Sheet); }},
            {nullptr, nullptr, L"Pulsa la que te guste, o cierra para quedarte con la tuya.", L"Press the one you like, or close to keep yours.", [] { return !Sheet; }},
            {L"Usar de fondo", L"Use it", L"Cuando te guste, pulsa «Usar de fondo». Si algo sale mal, Ctrl+Z lo deshace. Y arriba, en «Completo», tienes todas las herramientas.", L"When you like it, press \"Use it\". If something goes wrong, Ctrl+Z undoes it. And \"Full\", at the top, has every tool.", nullptr}}, true, true},
        {L"\xE790", L"Tu primera creación", L"Your first creation", L"", {
            {L"Añadir", L"Add", L"Todo lo que puedes poner está aquí. Pulsa «Añadir».", L"Everything you can use is here. Press \"Add\".", [] { return E.left == 1; }},
            {nullptr, nullptr, L"Pulsa cualquier cosa de la lista de la izquierda: aparece en el lienzo.", L"Press anything on the left list: it appears on the canvas.", more},
            {nullptr, nullptr, L"Arrástrala por el lienzo para moverla. Las esquinas cambian su tamaño.", L"Drag it on the canvas to move it. The corners change its size.", drawn},
            {L"Vida", L"Life", L"Ahora, que se mueva sola. Pulsa «Vida».", L"Now make it move by itself. Press \"Life\".", [] { return E.right == 2; }},
            {nullptr, nullptr, L"Elige a la derecha qué quieres que haga: seguir al ratón, flotar, latir con la música…", L"Choose on the right what it should do: follow the mouse, float, beat with the music…", [] { return Sel().acts.size() > Gu.acts; }},
            {L"Usar de fondo", L"Use it", L"Cuando te guste, pulsa «Usar de fondo». Si algo sale mal, Ctrl+Z lo deshace.", L"When you like it, press \"Use it\". If something goes wrong, Ctrl+Z undoes it.", nullptr}}, true},
        {L"\xF158", L"Tu primer mundo 3D", L"Your first 3D world", L"", {
            {L"Añadir", L"Add", L"Pulsa «Añadir».", L"Press \"Add\".", [] { return E.left == 1; }},
            {L"Elegir figura o mundo", L"Choose shape or world", L"Aquí están todas las figuras, a la vista. Púlsalo.", L"Every shape is here, in full view. Press it.", [] { return bool(Sheet); }},
            {nullptr, nullptr, L"Pulsa una figura, elige su material y su color, y después «Añadir al fondo».", L"Press a shape, choose its material and colour, then \"Add to the wallpaper\".", more},
            {nullptr, nullptr, L"Arrastra la figura para colocarla. Si arrastras el fondo, gira la cámara; la rueda acerca y aleja.", L"Drag the shape to place it. Drag the background to turn the camera; the wheel moves closer or away.", drawn},
            {nullptr, nullptr, L"¡Ya tienes un mundo! Añade más figuras: comparten luz, sombras y suelo.", L"You have a world! Add more shapes: they share light, shadows and ground.", nullptr}}, true},
        {L"\xE943", L"Tu primer guion, sin saber programar", L"Your first script, no coding needed", L"", {
            {L"Vida", L"Life", L"Un guion es una lista de órdenes para una capa. Pulsa «Vida».", L"A script is a list of orders for a layer. Press \"Life\".", [] { return E.right == 2; }},
            {L"Escribir un guion", L"Write a script", L"Pulsa «Escribir un guion». Se abre uno que ya funciona.", L"Press \"Write a script\". One that already works opens up.", [] { return CodeOpen(); }},
            {nullptr, nullptr, L"Cambia un número, por ejemplo 0.05 por 0.2, y mira el lienzo: se nota al momento. Si te equivocas, te dice en qué línea.", L"Change a number, for example 0.05 to 0.2, and watch the canvas: it shows at once. If you slip, it tells you which line.", drawn},
            {L"_Ayuda", L"_Help", L"En «Ayuda», junto al guion, está cada palabra explicada. Con un clic se escribe sola.", L"\"Help\", next to the script, explains every word. One click types it for you.", [] { return Co.tab == 1; }},
            {nullptr, nullptr, L"Y en «Recetas» tienes guiones hechos para empezar por ahí. ¡A probar!", L"And \"Recipes\" has ready-made scripts to start from. Have a go!", nullptr}}, true}};
    return g;
}
static void EndGuide(bool finished) {
    if (Gu.on < 0) return;
    Gu = {}; Heeded = false; CfgSet(L"guiado", L"1"); if (!finished) Say(P.creator ? Tr(L"Guía cerrada. Las tienes en «Ayuda».", L"Guide closed. Find them under \"Help\".") : Tr(L"Guía cerrada. Con F1 las tienes todas.", L"Guide closed. Press F1 to see them all.")); Repaint();
}
static void StepIn(int n) {
    auto& s = Guides()[Gu.on].steps; Gu.was = P.current; Gu.had = P.creator ? E.c.layers.size() : P.items.size(); Gu.undo = P.creator ? E.undo.size() : Z.undo.size(); Gu.acts = P.creator && E.open ? Sel().acts.size() : 0;
    while (n < (int)s.size() && s[n].done && s[n].done()) n++;      // lo que ya está hecho se salta
    if (n >= (int)s.size()) { EndGuide(true); return; }
    Gu.at = n; Gu.hit = Gu.seen = false; P.anim[L"guia"] = 0; Announce(Tr(s[n].es, s[n].en)); Repaint();
}
static void StartGuide(int k) {
    if (k < 0 || k >= (int)Guides().size()) return;
    if (Guides()[k].studio && P.creator) { SetEasy(Guides()[k].easy); E.left = Guides()[k].easy; E.right = 0; EasyShelf = -1; } EndEdit(true); P.menu.clear(); P.drawer = false; Gu = {}; Gu.on = k; Heeded = true; P.anim[L"guia0"] = P.anim[L"guia1"] = 0; P.anim[L"guia2"] = P.w; P.anim[L"guia3"] = P.h; StepIn(0);      // la luz empieza ocupando toda la ventana y se cierra sobre el botón
}
static void Guided(const D2D1_RECT_F& r) { if (Gu.on >= 0 && Gu.seen && !std::memcmp(&r, &Gu.src, sizeof r)) Gu.hit = true; }      // se ha pulsado lo iluminado
static bool Spot(std::wstring name, D2D1_RECT_F& out) {      // el botón que lleva ese texto; si hay varios, el de más arriba, o el de más abajo si empieza por «_»
    bool any = false, low = name[0] == L'_'; if (low) name.erase(0, 1); auto try_ = [&](const D2D1_RECT_F& r) { if (!any || (low ? r.top > out.top : r.top < out.top)) { out = r; any = true; } };
    for (auto& t : P.told) {
        if (t.name != name) continue;
        float x = (t.r.left + t.r.right) / 2, y = (t.r.top + t.r.bottom) / 2, least = P.w * P.h * .5f; const Hit* best = nullptr;
        for (auto& h : P.hits) { float a = (h.r.right - h.r.left) * (h.r.bottom - h.r.top); if (x >= h.r.left && x < h.r.right && y >= h.r.top && y < h.r.bottom && a < least && !(h.scrolls && (y < P.clipTop || y > P.clipBottom))) { least = a; best = &h; } }
        if (best) try_(best->r);
    }
    if (!any) for (auto& h : P.hits) if (h.tip && name == h.tip) try_(h.r);      // los que solo llevan dibujo
    return any;
}
static void DrawGuide() {
    if (Gu.on < 0 || P.page == PAGE_SETUP || (P.creator && (!E.open || E.phase < 9))) return;
    auto& g = Guides()[Gu.on]; auto* s = &g.steps[Gu.at];
    if (!P.ghost) {
        if (s->done ? s->done() : s->target && Gu.hit) { StepIn(Gu.at + 1); if (Gu.on < 0) return; s = &g.steps[Gu.at]; }
        Gu.seen = s->target && Spot(Tr(s->target, s->targetEn), Gu.src);
    }
    float in = To(L"guia", 1); bool last = Gu.at + 1 == (int)g.steps.size();
    if (Gu.seen) {
        D2D1_RECT_F to{Gu.src.left - 5, Gu.src.top - 5, Gu.src.right + 5, Gu.src.bottom + 5}; auto& h = Gu.hole; h = {To(L"guia0", to.left), To(L"guia1", to.top), To(L"guia2", to.right), To(L"guia3", to.bottom)};
        Com<ID2D1RectangleGeometry> all; Com<ID2D1RoundedRectangleGeometry> gap; Com<ID2D1GeometryGroup> both; P.d2d->CreateRectangleGeometry(D2D1_RECT_F{0, 0, P.w, P.h}, all.put()); P.d2d->CreateRoundedRectangleGeometry(D2D1_ROUNDED_RECT{h, 12, 12}, gap.put()); ID2D1Geometry* parts[] = {all.p, gap.p};
        if (all && gap && SUCCEEDED(P.d2d->CreateGeometryGroup(D2D1_FILL_MODE_ALTERNATE, parts, 2, both.put()))) { P.br->SetColor(Raw(0, .70f)); P.rt->FillGeometry(both, P.br); }
        for (int k = 5; k > 0; k--) Stroke({h.left - k * 2, h.top - k * 2, h.right + k * 2, h.bottom + k * 2}, 12.f + k * 2, C(kAcc, .10f), 3);
        Stroke(h, 12, C(kGlow), 2);
        // Lo de fuera no se pulsa por error: la luz parpadea para decir dónde es
        auto no = [] { P.anim[L"guia"] = .4f; }; AddHit({0, 0, P.w, h.top}, no); AddHit({0, h.bottom, P.w, P.h}, no); AddHit({0, h.top, h.left, h.bottom}, no); AddHit({h.right, h.top, P.w, h.bottom}, no);
    } else if (!P.ghost) { P.anim[L"guia0"] = P.anim[L"guia1"] = 0; P.anim[L"guia2"] = P.w; P.anim[L"guia3"] = P.h; }
    static Com<IDWriteTextFormat> big; if (!big) { P.dw->CreateTextFormat(L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 15.5f, L"es-ES", big.put()); if (!big) return; }
    std::wstring say = Tr(s->es, s->en); float w = 372, th = Tall(say, big, w - 44), h = th + 104, x, y; auto& o = Gu.hole;
    if (Gu.seen) { x = std::clamp((o.left + o.right - w) / 2, 16.f, std::max(16.f, P.w - w - 16)); y = o.bottom + 18; if (y + h > P.h - 12) y = o.top - h - 18; if (y < 12) { y = std::clamp((o.top + o.bottom - h) / 2, 12.f, std::max(12.f, P.h - h - 12)); x = o.right + 18 + w < P.w ? o.right + 18 : std::max(12.f, o.left - w - 18); } } else if (!P.creator) { x = P.w - w - 26; y = P.h - h - 26; } else { x = Sheet ? 30 : (P.w - w) / 2; y = CodeOpen() ? 104 : P.h - h - 46; }      // en Light Creator, donde no tape lo que hay que tocar
    y += (1 - in) * 10; D2D1_RECT_F b{x, y, x + w, y + h}; for (int k = 9; k > 0; k--) Stroke({b.left - k, b.top - k + 4, b.right + k, b.bottom + k + 4}, 16.f + k, Raw(0, .07f), 2);
    Fill(b, 16, C(Blend(kInk, 0xFFFFFF, .12f))); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 16, C(kGlow, .30f), 1); AddHit(b, [] {}); std::erase_if(P.told, [&](auto& t) { float cx = (t.r.left + t.r.right) / 2, cy = (t.r.top + t.r.bottom) / 2; return cx > b.left && cx < b.right && cy > b.top && cy < b.bottom; });      // lo que queda debajo no se lee
    Text(Tr(g.es, g.en), P.small_, {x + 22, y + 15, b.right - 60, y + 32}, C(kLabel)); Text(say, big, {x + 22, y + 38, b.right - 22, y + 40 + th}, C(kText, .3f + .7f * in));
    for (int k = 0, n = (int)g.steps.size(); k < n; k++) { float cx = x + 27 + k * 15.f, r = k == Gu.at ? 4.5f : 3.f; P.br->SetColor(k <= Gu.at ? C(kAcc) : C(0xFFFFFF, .22f)); P.rt->FillEllipse({{cx, b.bottom - 31}, r, r}, P.br); }
    auto next = last ? Tr(L"Terminar", L"Finish") : Tr(L"Siguiente", L"Next"); float nw = Width(next, P.mid) + 54; Button(last ? L"\xE73E" : L"\xE72A", next, {b.right - 16 - nw, b.bottom - 50, b.right - 16, b.bottom - 14}, last || !s->target, [last] { if (last) EndGuide(true); else { int n = Gu.at + 1; StepIn(n); } });
    if (!last) { auto out = Tr(L"Salir", L"Exit"); float ow = Width(out, P.mid) + 50; Button(L"\xE711", out, {b.right - 24 - nw - ow, b.bottom - 50, b.right - 24 - nw, b.bottom - 14}, false, [] { EndGuide(false); }); }
}
static void FirstGuide() { Start(L"blanco"); for (int k = 0; k < (int)Guides().size(); k++) if (Guides()[k].studio) { StartGuide(k); return; } }      // un lienzo limpio y la primera de Light Creator
static void StudioGuides() {      // en Light Creator se eligen desde «Ayuda»
    if (!E.open) { Say(Tr(L"Elige antes con qué empezar: una idea o un lienzo en blanco.", L"First choose where to start: an idea or a blank canvas.")); return; }
    auto at = P.menuAt; P.menu.clear(); for (int k = 0; k < (int)Guides().size(); k++) { auto& g = Guides()[k]; if (g.studio) P.menu.push_back({g.icon, Tr(g.es, g.en), [k] { if (Sheet) CloseSheet(); StartGuide(k); }}); } ShowMenu(); P.menuAt = at;
}

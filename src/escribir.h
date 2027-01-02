// Cuadros de texto de una línea: cursor con el ratón, selección, palabras enteras, deshacer y portapapeles.
// Lo usan el buscador, los nombres, los números de los mandos y cualquier cuadro hecho con Field().
static const size_t kNone = size_t(-1);
// Contraseñas: se pintan con puntos, no se copian y no dejan historial. Peek: el ojo está abierto y se leen.
static bool Peek = false; static bool Secret(const std::wstring& key) { return !key.rfind(L"#clave", 0); }
static std::wstring Seen(const std::wstring& key, const std::wstring& t) { return Secret(key) && !Peek ? std::wstring(t.size(), L'\x25CF') : t; }
static size_t AccountRoom(); static bool AccountKey(WPARAM k);      // los cuadros de la cuenta: cuenta.h

// Lo elegido: todo, un trozo entre la marca y el cursor, o nada (los dos iguales).
static std::pair<size_t, size_t> Span() {
    size_t n = P.text.size(); P.caret = std::min(P.caret, n); if (P.all) return {0, n};
    size_t m = P.mark == kNone ? P.caret : std::min(P.mark, n); return {std::min(m, P.caret), std::max(m, P.caret)};
}
static bool CutSpan() {
    auto [a, b] = Span(); P.all = false; P.mark = kNone; if (a == b) return false;
    P.text.erase(a, b - a); P.caret = a; return true;
}

// Deshacer dentro del cuadro. Cada cuadro empieza de cero; lo escrito seguido cuenta como un solo paso.
static struct { int turn = -1; bool typing = false; std::vector<std::pair<std::wstring, size_t>> back, fore; } Past;
static void Note(bool typing) {
    if (Secret(P.edit)) return; if (Past.turn != P.turn) Past = {P.turn}; bool same = typing && Past.typing && !Past.back.empty(); Past.typing = typing; if (same) return;
    if (Past.back.size() > 80) Past.back.erase(Past.back.begin()); Past.back.push_back({P.text, P.caret}); Past.fore.clear();
}
static void Rewind(bool forward) {
    if (Past.turn != P.turn) return; auto& from = forward ? Past.fore : Past.back; auto& to = forward ? Past.back : Past.fore; if (from.empty()) return;
    to.push_back({P.text, P.caret}); P.text = from.back().first; P.caret = from.back().second; from.pop_back(); P.all = false; P.mark = kNone; Past.typing = false;
}

static size_t Room() { if (size_t n = AccountRoom()) return n; return P.edit == L"#texto" || P.edit == L"#encima" ? 300 : P.edit[0] != L'#' || P.edit == L"#lista" || P.edit == L"#capa" || P.edit == L"#titulo" ? 60 : 200; }
static void Insert(const std::wstring& s) {
    Note(s.size() == 1 && s[0] != L' ' && !P.all && P.mark == kNone); CutSpan(); size_t most = Room();
    for (auto c : s) if (c >= 32 && c != 127 && P.text.size() < most) P.text.insert(P.caret++, 1, c);
    if (P.caret && IS_HIGH_SURROGATE(P.text[P.caret - 1]) && s.size() > 1) P.text.erase(--P.caret, 1);      // no cabía el emoji entero
    SaveField(); Repaint();
}
static void PasteText() { auto s = Clip(true); if (Secret(P.edit)) { while (!s.empty() && (s.back() == L'\n' || s.back() == L'\r')) s.pop_back(); if (!s.empty()) Insert(s); SecureZeroMemory(s.data(), s.size() * 2); return; } for (auto& c : s) if (c == L'\n' || c == L'\t') c = L' '; if (!s.empty()) Insert(s); }
static void CopyText(bool cut) { if (Secret(P.edit)) return; auto [a, b] = Span(); if (a != b && ToClip(P.text.substr(a, b - a)) && cut) { Note(false); CutSpan(); } }

// Un emoji son dos letras que van juntas.
static size_t Beside(size_t i, bool back) {
    auto& t = P.text; if (back) return i > 1 && IS_LOW_SURROGATE(t[i - 1]) && IS_HIGH_SURROGATE(t[i - 2]) ? i - 2 : i ? i - 1 : 0;
    return i + 1 < t.size() && IS_HIGH_SURROGATE(t[i]) && IS_LOW_SURROGATE(t[i + 1]) ? i + 2 : std::min(i + 1, t.size());
}
static size_t Word(size_t i, bool back) {
    auto& t = P.text; if (Secret(P.edit)) return back ? 0 : t.size();      // dónde acaba cada palabra ya sería una pista
    auto in = [&](size_t k) { return IsCharAlphaNumericW(t[k]) || t[k] == L'_' || IS_HIGH_SURROGATE(t[k]) || IS_LOW_SURROGATE(t[k]); };
    if (back) { while (i && !in(i - 1)) i--; while (i && in(i - 1)) i--; } else { while (i < t.size() && in(i)) i++; while (i < t.size() && !in(i)) i++; } return i;
}
static bool EditKey(WPARAM k) {
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0; if (AccountKey(k)) return true;
    if (k == VK_RETURN || k == VK_TAB) { EndEdit(true); return true; } if (k == VK_ESCAPE) { EndEdit(false); return true; }
    if (k == VK_HOME || k == VK_END || k == VK_LEFT || k == VK_RIGHT) {
        bool back = k == VK_HOME || k == VK_LEFT; auto [a, b] = Span(); if (P.all) { P.mark = 0; P.caret = b; P.all = false; }
        if (shift && P.mark == kNone) P.mark = P.caret;
        if (k == VK_HOME) P.caret = 0; else if (k == VK_END) P.caret = P.text.size(); else if (!shift && a != b && !ctrl) P.caret = back ? a : b; else P.caret = ctrl ? Word(P.caret, back) : Beside(P.caret, back);
        if (!shift) P.mark = kNone; Past.typing = false; Repaint(); return true;
    }
    if (k == VK_BACK || k == VK_DELETE) {
        if (shift && k == VK_DELETE) CopyText(true);
        else { auto [a, b] = Span(); bool some = a != b; Note(!some && !ctrl); if (!CutSpan()) { size_t to = ctrl ? Word(P.caret, k == VK_BACK) : Beside(P.caret, k == VK_BACK), x = std::min(to, P.caret), y = std::max(to, P.caret); P.text.erase(x, y - x); P.caret = x; } }
    }
    else if (k == VK_INSERT && (ctrl || shift)) { if (shift) PasteText(); else CopyText(false); }
    else if (ctrl && k == 'A') { P.all = !P.text.empty(); P.mark = kNone; }
    else if (ctrl && (k == 'C' || k == 'X')) CopyText(k == 'X');
    else if (ctrl && k == 'V') PasteText();
    else if (ctrl && (k == 'Z' || k == 'Y')) Rewind(k == 'Y' || shift);
    else return false;
    SaveField(); Repaint(); return true;
}

// ---------- Con el ratón ----------
static size_t TextAt(float x) {
    BOOL tail = FALSE, in = FALSE; DWRITE_HIT_TEST_METRICS m{}; if (auto l = Lay(Seen(P.edit, P.text), P.mid, 2000, 100, LEFT)) l->HitTestPoint(x - P.inkAt, 8, &tail, &in, &m);
    return std::min(P.text.size(), size_t(m.textPosition + (tail ? m.length : 0)));
}
static void TextPress(const Hit& h, float x) {      // un clic pone el cursor; dos eligen la palabra y tres, todo
    static ULONGLONG at = 0; static float was = -99; static int times = 0; auto now = GetTickCount64(); bool fresh = P.edit != h.write;
    times = !fresh && now - at < GetDoubleClickTime() && std::abs(x - was) < 5 ? times % 3 + 1 : 1; at = now; was = x;
    if (fresh) { auto key = h.write; float ink = h.r.left + h.inset; if (key[0] == L'#') StartField(key); else StartEdit(key); P.inkAt = ink; }
    P.all = false; size_t c = TextAt(x); Past.typing = false;
    if (times == 3) { P.all = !P.text.empty(); P.mark = kNone; }
    else if (times == 2) { size_t a = c, b = c; auto in = [&](size_t k) { return P.text[k] != L' ' || Secret(P.edit); }; while (a && in(a - 1)) a--; while (b < P.text.size() && in(b)) b++; P.mark = a; P.caret = b; }
    else if (GetKeyState(VK_SHIFT) < 0 && !fresh) { if (P.mark == kNone) P.mark = P.caret; P.caret = c; P.writing = true; }
    else { P.caret = P.mark = c; P.writing = true; }
    Repaint();
}
static void TextDrag(float x) { if (size_t c = TextAt(x); c != P.caret) { P.caret = c; Repaint(); } }
static void TextMenu(const std::wstring& key) {
    if (P.edit != key) { if (key[0] == L'#') StartField(key); else StartEdit(key); } auto [a, b] = Span(); bool some = a != b; P.menu.clear();
    auto add = [](const wchar_t* icon, const wchar_t* name, void (*act)()) { P.menu.push_back({icon, name, [act] { P.inBox = true; act(); }}); };
    if (some && !Secret(key)) { add(L"\xE8C6", Tr(L"Cortar", L"Cut"), [] { CopyText(true); SaveField(); }); add(L"\xE8C8", Tr(L"Copiar", L"Copy"), [] { CopyText(false); }); }
    add(L"\xE77F", Tr(L"Pegar", L"Paste"), PasteText); if (!P.text.empty()) add(L"\xE8B3", Tr(L"Seleccionar todo", L"Select all"), [] { P.all = true; }); ShowMenu();
}

// ---------- Dibujo ----------
static void TextLine(D2D1_RECT_F e, float pad) {      // el texto que se está escribiendo, con su cursor. Solo se desliza cuando el cursor se sale
    auto [a, b] = Span(); auto t = Seen(P.edit, P.text); float room = e.right - e.left - pad - 12, to = Width(t.substr(0, P.caret), P.mid), cy = (e.top + e.bottom) / 2;
    if (P.slid == P.turn) { if (to - P.slide > room) P.slide = to - room; if (to < P.slide) P.slide = to; P.slide = std::clamp(P.slide, 0.f, std::max(0.f, Width(t, P.mid) - room)); } else { P.slid = P.turn; P.slide = std::max(0.f, to - room); }
    float x = P.inkAt = e.left + pad - P.slide; P.rt->PushAxisAlignedClip({e.left + pad - 2, e.top, e.right - 4, e.bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
    if (a != b) Fill({x - 1 + Width(t.substr(0, a), P.mid), cy - 10, x + 1 + Width(t.substr(0, b), P.mid), cy + 10}, 3, C(kAcc, .6f));
    Text(t, P.mid, {x, cy - 10, x + 2000, cy + 12}, C(kText)); if (!P.all) Fill({x + to, cy - 9, x + 1.5f + to, cy + 9}, 0, C(0xFFFFFF)); P.rt->PopAxisAlignedClip();
}
// Marca el último botón añadido como cuadro de texto: el ratón escribe ahí en vez de pulsar.
static void Writable(int hit, const std::wstring& key, float inset) { auto& h = P.hits[hit]; h.write = key; h.inset = inset; h.alt = [key] { TextMenu(key); }; }
static void Field(const std::wstring& key, const wchar_t* hint, const wchar_t* icon, D2D1_RECT_F b) {
    bool on = P.edit == key; int i = AddHit(b, [key] { StartField(key); P.inBox = true; }); float hot = To(L"campo" + key, P.hot == i ? 1.f : 0.f), pad = icon ? 36.f : 12.f, cy = (b.top + b.bottom) / 2; Writable(i, key, pad);
    Fill(b, 9, C(0x000000, .28f)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 9, on ? C(kAcc) : C(0xFFFFFF, .10f + .10f * hot), on ? 1.6f : 1); if (icon) Text(icon, P.iconS, {b.left + 10, cy - 7, b.left + 30, cy + 10}, C(kLabel), CENTER);
    auto t = Seen(key, P.field[key]); if (on && !(P.text.empty() && hint)) TextLine(b, pad); else if (on) { Text(hint, P.body, {b.left + pad + 3, cy - 10, b.right - 6, cy + 12}, C(Blend(kDim, kText, .30f), .85f)); TextLine(b, pad); } else Text(t.empty() ? hint : t, t.empty() ? P.body : P.mid, {b.left + pad, cy - 10, b.right - 6, cy + 12}, t.empty() ? C(Blend(kDim, kText, .30f), .9f) : C(kText)); FocusRing(i, b, 9);
}

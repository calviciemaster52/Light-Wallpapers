// Editor de código de varias líneas. Es parte de panel.cpp. Quien lo usa llama a CodeBox en cada repintado y guarda él el texto; lo escrito se le
// entrega al dibujar (changed), así que nunca se toca un texto que ya no exista. Solo se componen las líneas que se ven.
struct CodeMark { int line; std::wstring what; };      // un error; la primera línea es la 0
static std::vector<std::wstring> CodeWords;            // lo que propone al escribir; lo rellena quien pone el editor
static const size_t kCodeMax = 64 * 1024;
struct CodeStep { std::wstring text; size_t caret, mark; };
static struct {
    std::wstring key, buf; size_t caret = 0, mark = 0; bool active = false, seen = false, fresh = false, follow = false, closed = false; float sx = 0, sy = 0, cw = 7.7f, goal = -1; D2D1_RECT_F r{}, in{};      // mark: el otro extremo de la selección; fresh: escrito y aún sin entregar
    std::vector<size_t> lines{0}; std::vector<CodeStep> undo, redo; int kind = 0; ULONGLONG at = 0, click = 0; int clicks = 0; Com<IDWriteTextFormat> font; std::vector<std::wstring> offer; int pick = 0; size_t from = 0; float grab = 0;
} Cx;
static const float kRow = 20;
static const wchar_t* const kCodeKeys[] = {L"si", L"no", L"mientras", L"repetir", L"como", L"funcion", L"función", L"devolver", L"siempre", L"al", L"empezar", L"pulsar", L"cada", L"mando", L"verdadero", L"falso", L"y", L"o",
    L"if", L"else", L"while", L"repeat", L"as", L"function", L"return", L"always", L"on", L"start", L"click", L"every", L"slider", L"true", L"false", L"and", L"or", L"not"};
static bool CodeActive() { return Cx.active; }
static void CodeBlur() { if (Cx.active) { Cx.active = false; Cx.offer.clear(); Repaint(); } }
static bool InWord(wchar_t c) { return iswalnum(c) || c == L'_'; }
static void CodeDrawn(bool start) { if (start) Cx.seen = false; else if (!Cx.seen) { Cx.active = Cx.fresh = false; Cx.offer.clear(); SaidMost = 260; } }      // antes y después de cada repintado
static void CodeFlush() { if (Cx.fresh && P.wnd) UpdateWindow(P.wnd); }      // que lo último escrito llegue a su dueño antes de hacer otra cosa
static void CodeLines() { Cx.lines.assign(1, 0); for (size_t i = 0; i < Cx.buf.size(); i++) if (Cx.buf[i] == L'\n') Cx.lines.push_back(i + 1); }
static int LineOf(size_t at) { return int(std::upper_bound(Cx.lines.begin(), Cx.lines.end(), at) - Cx.lines.begin()) - 1; }
static size_t LineEnd(int k) { return k + 1 < (int)Cx.lines.size() ? Cx.lines[k + 1] - 1 : Cx.buf.size(); }
static std::wstring LineText(int k) { return Cx.buf.substr(Cx.lines[k], LineEnd(k) - Cx.lines[k]); }
// Con Consolas todas las letras miden lo mismo; solo se mide de verdad una línea con signos raros (emojis, chino...).
static bool Plain(const std::wstring& s) { return std::all_of(s.begin(), s.end(), [](wchar_t c) { return c < 0x250 || (c >= 0x370 && c < 0x530); }); }
static float CodeX(const std::wstring& s, size_t n) { return Plain(s) ? n * Cx.cw : Width(s.substr(0, n), Cx.font); }
static size_t CodeCol(const std::wstring& s, float x) { if (Plain(s)) return std::min(s.size(), size_t(std::max(0.f, x / Cx.cw + .5f))); size_t n = 0; while (n < s.size() && (CodeX(s, n) + CodeX(s, n + 1)) / 2 < x) n++; if (n && n < s.size() && IS_LOW_SURROGATE(s[n])) n++; return n; }
static size_t CodeAt(float x, float y) { int k = std::clamp(int(std::floor((y - Cx.in.top + Cx.sy) / kRow)), 0, (int)Cx.lines.size() - 1); return Cx.lines[k] + CodeCol(LineText(k), x - Cx.in.left + Cx.sx); }
static void CodeGo(size_t at, bool keep) { Cx.caret = std::min(at, Cx.buf.size()); if (!keep) Cx.mark = Cx.caret; Cx.follow = true; Cx.goal = -1; Cx.kind = 0; Cx.offer.clear(); Repaint(); }
// Cada paso de deshacer es el texto entero. Lo que se teclea seguido cuenta como uno solo, y entre todos no pasan de cuatro megas.
static void CodeSave(int kind) {
    auto now = GetTickCount64(); bool same = kind && kind == Cx.kind && now - Cx.at < 900; Cx.at = now; Cx.kind = kind; Cx.redo.clear(); if (same) return; Cx.undo.push_back({Cx.buf, Cx.caret, Cx.mark}); size_t n = 0; for (auto& u : Cx.undo) n += u.text.size() * 2; while (Cx.undo.size() > 1 && (n > 4 << 20 || Cx.undo.size() > 300)) { n -= Cx.undo[0].text.size() * 2; Cx.undo.erase(Cx.undo.begin()); }
}
static void CodeDone() { CodeLines(); Cx.fresh = Cx.follow = true; Cx.goal = -1; Repaint(); }
static bool CodePut(std::wstring s, int kind) {      // sustituye lo elegido
    size_t a = std::min(Cx.caret, Cx.mark), b = std::max(Cx.caret, Cx.mark); if (Cx.buf.size() - (b - a) + s.size() > kCodeMax) { Say(Tr(L"El código no puede pasar de 64 KB.", L"Code can't be longer than 64 KB.")); return false; } if (s.empty() && a == b) return false;
    CodeSave(a == b ? kind : 0); Cx.buf.replace(a, b - a, s); Cx.caret = Cx.mark = a + s.size(); CodeDone(); return true;
}
static void CodeBack(bool forward) { auto &a = forward ? Cx.redo : Cx.undo, &b = forward ? Cx.undo : Cx.redo; if (a.empty()) return; b.push_back({Cx.buf, Cx.caret, Cx.mark}); auto s = std::move(a.back()); a.pop_back(); Cx.buf = std::move(s.text); Cx.caret = std::min(s.caret, Cx.buf.size()); Cx.mark = std::min(s.mark, Cx.buf.size()); Cx.kind = 0; Cx.offer.clear(); CodeDone(); }
static void CodeOffer() {      // palabras que empiezan como lo que se está escribiendo
    Cx.offer.clear(); Cx.pick = 0; size_t a = Cx.caret; while (a && InWord(Cx.buf[a - 1])) a--; if (Cx.caret - a < 2 || iswdigit(Cx.buf[a]) || (Cx.caret < Cx.buf.size() && InWord(Cx.buf[Cx.caret]))) return; int k = LineOf(a); if (auto c = Cx.buf.find(L"//", Cx.lines[k]); c != Cx.buf.npos && c < a) return;
    Cx.from = a; auto w = Cx.buf.substr(a, Cx.caret - a); auto add = [&](const std::wstring& s) { if (Cx.offer.size() < 8 && s.size() > w.size() && CompareStringEx(LOCALE_NAME_INVARIANT, NORM_IGNORECASE | NORM_IGNORENONSPACE, s.c_str(), (int)w.size(), w.c_str(), (int)w.size(), nullptr, nullptr, 0) == CSTR_EQUAL && std::find(Cx.offer.begin(), Cx.offer.end(), s) == Cx.offer.end()) Cx.offer.push_back(s); };
    for (auto& s : CodeWords) if (s == w) return; for (auto s : kCodeKeys) if (w == s) return;      // ya es una palabra entera: que Intro no la cambie por otra
    for (auto& s : CodeWords) add(s); for (auto s : kCodeKeys) add(s);
}
static void CodeTake() { auto s = Cx.offer[std::clamp(Cx.pick, 0, (int)Cx.offer.size() - 1)]; Cx.mark = Cx.from; Cx.offer.clear(); CodePut(s, 0); }
static void CodeShift(bool out) {      // sangría de todas las líneas elegidas
    int a = LineOf(std::min(Cx.caret, Cx.mark)), b = LineOf(std::max(Cx.caret, Cx.mark)); if (b > a && std::max(Cx.caret, Cx.mark) == Cx.lines[b]) b--; if (!out && Cx.buf.size() + 2 * size_t(b - a + 1) > kCodeMax) return; CodeSave(0); size_t from = Cx.lines[a], to = LineEnd(b);
    for (int k = b; k >= a; k--) { size_t p = Cx.lines[k]; if (!out) { if (LineEnd(k) > p) { Cx.buf.insert(p, 2, L' '); to += 2; } } else for (int n = 0; n < 2 && p < Cx.buf.size() && Cx.buf[p] == L' '; n++) { Cx.buf.erase(p, 1); to--; } } Cx.mark = from; Cx.caret = to; CodeDone();
}
static void CodeNote() {      // pone o quita // en las líneas elegidas
    int a = LineOf(std::min(Cx.caret, Cx.mark)), b = LineOf(std::max(Cx.caret, Cx.mark)); auto first = [](int k) { size_t p = Cx.lines[k]; while (p < LineEnd(k) && Cx.buf[p] == L' ') p++; return p; }; bool all = true; for (int k = a; k <= b; k++) if (size_t p = first(k); p < LineEnd(k) && Cx.buf.compare(p, 2, L"//")) all = false; if (!all && Cx.buf.size() + 3 * size_t(b - a + 1) > kCodeMax) return; CodeSave(0);
    size_t tail = Cx.buf.size() - LineEnd(b); for (int k = b; k >= a; k--) { size_t p = first(k); if (p >= LineEnd(k)) continue; if (all) Cx.buf.erase(p, Cx.buf.compare(p, 3, L"// ") ? 2 : 3); else Cx.buf.insert(p, L"// "); } CodeLines(); Cx.mark = a == b ? Cx.buf.size() - tail : Cx.lines[a]; Cx.caret = Cx.buf.size() - tail; CodeDone();
}
static bool CodeChar(wchar_t c) {
    if (!Cx.active) return false; if (c < 32 || c == 127) return true; if (c == L'}') { int k = LineOf(Cx.caret); auto s = Cx.buf.substr(Cx.lines[k], Cx.caret - Cx.lines[k]); if (Cx.caret == Cx.mark && s.size() > 1 && s.find_first_not_of(L' ') == s.npos) Cx.mark = Cx.caret - 2; }      // la llave que cierra vuelve sola a su sitio
    if (CodePut(std::wstring(1, c), c == L' ' ? 2 : 1)) { if (InWord(c)) CodeOffer(); else Cx.offer.clear(); } return true;
}
static bool CodeKey(WPARAM k) {      // verdadero si se ha quedado la tecla
    if (!Cx.active) return false; bool alt = GetKeyState(VK_MENU) < 0, ctrl = GetKeyState(VK_CONTROL) < 0 && !alt, shift = GetKeyState(VK_SHIFT) < 0; size_t a = std::min(Cx.caret, Cx.mark), b = std::max(Cx.caret, Cx.mark), n = Cx.buf.size(); int line = LineOf(Cx.caret), last = (int)Cx.lines.size() - 1;      // con AltGr Windows dice también Ctrl
    if (!Cx.offer.empty() && !ctrl) { int m = (int)Cx.offer.size(); if (k == VK_DOWN || k == VK_UP) { Cx.pick = (Cx.pick + (k == VK_DOWN ? 1 : m - 1)) % m; Repaint(); return true; } if (k == VK_TAB || k == VK_RETURN) { CodeTake(); return true; } if (k == VK_ESCAPE) { Cx.offer.clear(); Repaint(); return true; } }
    auto left = [&](size_t p) { if (p) p--; if (p && IS_LOW_SURROGATE(Cx.buf[p])) p--; return p; }; auto right = [&](size_t p) { if (p < n) p++; if (p < n && IS_LOW_SURROGATE(Cx.buf[p])) p++; return p; };
    auto word = [&](size_t p, bool fwd) { if (fwd) { while (p < n && !InWord(Cx.buf[p])) p++; while (p < n && InWord(Cx.buf[p])) p++; } else { while (p && !InWord(Cx.buf[p - 1])) p--; while (p && InWord(Cx.buf[p - 1])) p--; } return p; };
    auto rows = [&](int by) { auto s = LineText(line); float x = Cx.goal >= 0 ? Cx.goal : CodeX(s, Cx.caret - Cx.lines[line]); int to = line + by; size_t at = to < 0 ? 0 : to > last ? n : Cx.lines[to] + CodeCol(LineText(to), x); CodeGo(at, shift); Cx.goal = x; }; int page = std::max(1, int((Cx.in.bottom - Cx.in.top) / kRow) - 1);
    switch (k) {
    case VK_LEFT: CodeGo(a != b && !shift && !ctrl ? a : ctrl ? word(Cx.caret, false) : left(Cx.caret), shift); return true;
    case VK_RIGHT: CodeGo(a != b && !shift && !ctrl ? b : ctrl ? word(Cx.caret, true) : right(Cx.caret), shift); return true;
    case VK_UP: rows(-1); return true; case VK_DOWN: rows(1); return true; case VK_PRIOR: rows(-page); return true; case VK_NEXT: rows(page); return true;
    case VK_HOME: { size_t s = ctrl ? 0 : Cx.lines[line], p = s; if (!ctrl) { while (p < LineEnd(line) && Cx.buf[p] == L' ') p++; if (p == Cx.caret) p = s; } CodeGo(p, shift); return true; }
    case VK_END: CodeGo(ctrl ? n : LineEnd(line), shift); return true;
    case VK_BACK: if (a == b) { auto t = Cx.buf.substr(Cx.lines[line], a - Cx.lines[line]); a = ctrl ? word(a, false) : !t.empty() && t.size() % 2 == 0 && t.find_first_not_of(L' ') == t.npos ? a - 2 : left(a); if (a == b) return true; CodeSave(3); } else CodeSave(0); Cx.buf.erase(a, b - a); Cx.caret = Cx.mark = a; CodeDone(); if (!Cx.offer.empty()) CodeOffer(); return true;
    case VK_DELETE: if (a == b) b = ctrl ? word(b, true) : right(b); if (a == b) return true; CodeSave(Cx.caret == Cx.mark ? 4 : 0); Cx.buf.erase(a, b - a); Cx.caret = Cx.mark = a; Cx.offer.clear(); CodeDone(); return true;
    case VK_RETURN: { size_t s = Cx.lines[LineOf(a)], p = s; while (p < a && Cx.buf[p] == L' ') p++; std::wstring pad(p - s, L' '); size_t q = a; while (q > s && Cx.buf[q - 1] == L' ') q--; bool open = q > s && Cx.buf[q - 1] == L'{', shut = open && b < n && Cx.buf[b] == L'}'; Cx.offer.clear(); if (CodePut(L"\n" + pad + (open ? L"  " : L"") + (shut ? L"\n" + pad : L""), 0) && shut) { Cx.caret = Cx.mark = Cx.caret - pad.size() - 1; } return true; }
    case VK_TAB: if (ctrl) return false; if (shift || LineOf(a) != LineOf(b)) CodeShift(shift); else CodePut(std::wstring(2 - (a - Cx.lines[LineOf(a)]) % 2, L' '), 0); return true;
    case VK_ESCAPE: CodeBlur(); return true;
    }
    if (!ctrl) return !(k >= VK_F1 && k <= VK_F24) && k != VK_APPS;      // las letras llegan después, por CodeChar; que nadie las tome por atajos
    switch (k) {
    case 'A': Cx.mark = 0; Cx.caret = n; Cx.offer.clear(); Repaint(); return true; case 'Z': CodeBack(shift); return true; case 'Y': CodeBack(true); return true;
    case 'C': case 'X': if (a == b) { a = Cx.lines[line]; b = std::min(n, LineEnd(line) + 1); } if (a == b) return true; { std::wstring s; for (auto c : Cx.buf.substr(a, b - a)) { if (c == L'\n') s += L'\r'; s += c; } if (ToClip(s) && k == 'X') { Cx.mark = a; Cx.caret = b; CodePut(L"", 0); } } return true;      // sin nada elegido, la línea entera
    case 'V': { std::wstring s; for (auto c : Clip(true)) if (c == L'\t') s += L"  "; else if (c == L'\n' || (c >= 32 && c != 127)) s += c; if (!s.empty()) CodePut(s, 0); Cx.offer.clear(); return true; }
    case VK_OEM_2: case VK_DIVIDE: case '7': CodeNote(); return true;      // Ctrl+/; en un teclado español la barra está en el 7
    case VK_SPACE: CodeOffer(); Repaint(); return true;
    }
    return false;
}
static bool CodeWheel(int by, float x, float y) { auto& r = Cx.r; if (!Cx.seen || x < r.left || x > r.right || y < r.top || y > r.bottom) return false; if (GetKeyState(VK_SHIFT) < 0) Cx.sx -= by * .6f; else Cx.sy -= by * .5f; Cx.offer.clear(); Repaint(); return true; }
static void CodeMouse(int what, float x, float y) {
    if (what == 0) { EndEdit(true); Cx.active = true; auto now = GetTickCount64(); Cx.clicks = now - Cx.click < GetDoubleClickTime() ? Cx.clicks % 3 + 1 : 1; Cx.click = now; size_t at = CodeAt(x, y); CodeGo(at, GetKeyState(VK_SHIFT) < 0);
        if (Cx.clicks == 2) { size_t a = at, b = at; while (a && InWord(Cx.buf[a - 1])) a--; while (b < Cx.buf.size() && InWord(Cx.buf[b])) b++; Cx.mark = a; Cx.caret = b; } if (Cx.clicks == 3) { int k = LineOf(at); Cx.mark = Cx.lines[k]; Cx.caret = std::min(Cx.buf.size(), LineEnd(k) + 1); } return; }
    if (what == 1 && Cx.clicks == 1) { Cx.caret = CodeAt(x, y); Cx.follow = true; Cx.kind = 0; Repaint(); }
}
static void CodeTint(const std::wstring& s, float x, float y) {      // una línea, con sus colores
    static const std::unordered_map<std::wstring, int> keys = [] { std::unordered_map<std::wstring, int> m; for (auto k : kCodeKeys) m[k] = 1; return m; }(); size_t i = 0, n = s.size();
    while (i < n) {
        size_t a = i; UINT col = 0xE6E8F0; wchar_t c = s[i]; if (c == L' ') { i++; continue; }
        if (c == L'/' && i + 1 < n && s[i + 1] == L'/') { i = n; col = 0x7C8499; } else if (c == L'"') { i++; while (i < n && s[i] != L'"') i++; if (i < n) i++; col = 0xA5DB8C; }
        else if (iswdigit(c)) { while (i < n && (iswalnum(s[i]) || s[i] == L'.')) i++; col = 0xF2B179; } else if (InWord(c)) { while (i < n && InWord(s[i])) i++; size_t q = i; while (q < n && s[q] == L' ') q++; auto w = s.substr(a, i - a); CharLowerBuffW(w.data(), (DWORD)w.size()); col = keys.count(w) ? 0xC79BFF : q < n && s[q] == L'(' ? 0x7FC8FF : 0xE6E8F0; }
        else { while (i < n && s[i] != L' ' && s[i] != L'"' && !InWord(s[i]) && !(s[i] == L'/' && i + 1 < n && s[i + 1] == L'/')) i++; if (i == a) i++; col = 0xA8B0C8; }
        float x0 = x + CodeX(s, a); if (x0 > Cx.in.right) return; if (x + CodeX(s, i) < Cx.in.left) continue; size_t cut = std::min(i - a, size_t(1200)); Text(s.substr(a, cut), Cx.font, {x0, y + 1, x0 + 12000, y + kRow}, C(col));
    }
}
static void CodeBox(const std::wstring& key, D2D1_RECT_F r, std::wstring& text, const std::vector<CodeMark>& marks, std::function<void()> changed) {
    if (!Cx.font) { P.dw->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 14, L"es-ES", Cx.font.put()); if (!Cx.font) return; Cx.font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); Cx.cw = Width(std::wstring(100, L'0'), Cx.font) / 100; }
    if (Cx.key != key) { Cx.key = key; Cx.buf.clear(); Cx.undo.clear(); Cx.redo.clear(); Cx.offer.clear(); Cx.caret = Cx.mark = 0; Cx.sx = Cx.sy = 0; Cx.fresh = false; Cx.buf = text; CodeLines(); }
    else if (Cx.fresh && !P.ghost) { Cx.fresh = false; text = Cx.buf; if (changed) changed(); } else if (!Cx.fresh && text != Cx.buf) { if (!Cx.buf.empty()) { CodeSave(0); } Cx.buf = text; CodeLines(); Cx.caret = std::min(Cx.caret, Cx.buf.size()); Cx.mark = std::min(Cx.mark, Cx.buf.size()); }      // lo ha cambiado otro: un ejemplo, un deshacer del lienzo
    SaidMost = 900; Cx.seen = true; Cx.r = r; float foot = marks.empty() ? 0 : 26.f; int n = (int)Cx.lines.size(), digits = 2; for (int k = n; k >= 100; k /= 10) digits++; float side = digits * Cx.cw + 24; Cx.in = {r.left + side, r.top + 8, r.right - 12, r.bottom - 8 - foot}; auto& in = Cx.in; float wide = in.right - in.left, high = in.bottom - in.top; int line = LineOf(Cx.caret);
    if (std::exchange(Cx.follow, false)) { float y = line * kRow, x = CodeX(LineText(line), Cx.caret - Cx.lines[line]); if (y < Cx.sy) Cx.sy = y; if (y + kRow > Cx.sy + high) Cx.sy = y + kRow - high; if (x < Cx.sx + 20) Cx.sx = x - 60; if (x > Cx.sx + wide - 20) Cx.sx = x - wide + 60; }
    Cx.sy = std::clamp(Cx.sy, 0.f, std::max(0.f, n * kRow - high + kRow)); int top = int(Cx.sy / kRow), end = std::min(n, int((Cx.sy + high) / kRow) + 1); float most = 0; for (int k = top; k < end; k++) most = std::max(most, CodeX(LineText(k), LineEnd(k) - Cx.lines[k])); Cx.sx = std::clamp(Cx.sx, 0.f, std::max(0.f, most - wide + 80));
    Fill(r, 9, C(0x0A0C13, .92f)); Stroke({r.left + .5f, r.top + .5f, r.right - .5f, r.bottom - .5f}, 9, Cx.active ? C(kAcc) : C(0xFFFFFF, .12f), Cx.active ? 1.6f : 1); int i = AddHit(r, [] { EndEdit(true); Cx.active = true; Cx.follow = true; }); P.hits[i].pad = CodeMouse; FocusRing(i, r, 9);
    size_t a = std::min(Cx.caret, Cx.mark), b = std::max(Cx.caret, Cx.mark); P.rt->PushAxisAlignedClip({r.left + 2, in.top, r.right - 2, in.bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
    for (int k = top; k < end; k++) { float y = in.top + k * kRow - Cx.sy; bool bad = std::any_of(marks.begin(), marks.end(), [k](auto& m) { return m.line == k; }); if (k == line && Cx.active) Fill({r.left + 2, y, r.right - 2, y + kRow}, 0, C(0xFFFFFF, .045f)); Text(std::to_wstring(k + 1), Cx.font, {r.left + 4, y + 1, in.left - 12, y + kRow}, bad ? C(kRed) : C(0x7C8499, k == line ? 1.f : .65f), RIGHT); }
    P.rt->PopAxisAlignedClip(); P.rt->PushAxisAlignedClip({in.left - 2, in.top, in.right, in.bottom}, D2D1_ANTIALIAS_MODE_ALIASED);
    for (int k = top; k < end; k++) {
        float y = in.top + k * kRow - Cx.sy, x = in.left - Cx.sx; auto s = LineText(k); size_t s0 = Cx.lines[k], s1 = LineEnd(k); if (a != b && a <= s1 && b >= s0) { float x0 = x + CodeX(s, std::max(a, s0) - s0), x1 = x + CodeX(s, std::min(b, s1) - s0) + (b > s1 ? Cx.cw : 0); Fill({x0, y, x1, y + kRow}, 2, C(kAcc, Cx.active ? .45f : .25f)); }
        CodeTint(s, x, y); for (auto& m : marks) if (m.line == k) { float x1 = x + std::max(Cx.cw * 2, CodeX(s, s.size())); Fill({x + CodeX(s, std::min(s.size(), s.find_first_not_of(L' '))), y + kRow - 2, x1, y + kRow - .5f}, 0, C(kRed)); }
    }
    if (Cx.active) { float x = in.left - Cx.sx + CodeX(LineText(line), Cx.caret - Cx.lines[line]), y = in.top + line * kRow - Cx.sy; Fill({x - .5f, y + 2, x + 1.2f, y + kRow - 2}, 0, C(0xFFFFFF)); }
    P.rt->PopAxisAlignedClip();
    if (n * kRow > high) { float all = n * kRow + kRow, bar = std::max(28.f, high * high / all), run = high - bar, span = std::max(1.f, all - high), y = in.top + run * std::min(1.f, Cx.sy / span); D2D1_RECT_F t{r.right - 11, in.top, r.right - 1, in.bottom}; int h = AddHit(t, [] {}); P.hits[h].pad = [run, span, y, bar](int what, float, float my) { if (what == 0) Cx.grab = my >= y && my <= y + bar ? my - y : bar / 2; if (what < 2 && run > 1) { Cx.sy = (my - Cx.in.top - Cx.grab) / run * span; Repaint(); } }; Fill({r.right - 8, y, r.right - 4, y + bar}, 2, C(0xFFFFFF, P.hot == h ? .5f : .25f)); }
    if (foot) { auto m = std::find_if(marks.begin(), marks.end(), [line](auto& q) { return q.line == line; }); if (m == marks.end()) m = marks.begin(); int to = std::clamp(m->line, 0, n - 1); D2D1_RECT_F f{r.left + 1, r.bottom - foot, r.right - 1, r.bottom - 1}; int h = AddHit(f, [to] { EndEdit(true); Cx.active = true; CodeGo(Cx.lines[std::min(to, (int)Cx.lines.size() - 1)], false); }); Fill(f, 8, C(kRed, P.hot == h ? .24f : .15f)); Text(Tr(L"Línea ", L"Line ") + std::to_wstring(to + 1) + L": " + m->what, P.body, {f.left + 12, f.top + 3, f.right - 8, f.bottom}, C(0xFFD5CF)); }
    if (Cx.active && !Cx.offer.empty()) {      // lo que propone, siempre dentro del propio cuadro
        float w = 0; for (auto& s : Cx.offer) w = std::max(w, s.size() * Cx.cw); w += 28; float h = Cx.offer.size() * 24.f + 8, x = std::clamp(in.left - Cx.sx + CodeX(LineText(line), Cx.from - Cx.lines[line]), in.left, std::max(in.left, in.right - w)), y = in.top + (line + 1) * kRow - Cx.sy + 2; if (y + h > r.bottom) y = std::max(r.top, y - h - kRow - 4); D2D1_RECT_F q{x, y, x + w, y + h}; Fill(q, 8, C(Blend(kInk, 0xFFFFFF, .14f))); Stroke(q, 8, C(0xFFFFFF, .18f), 1); AddHit(q, [] {});
        for (int k = 0; k < (int)Cx.offer.size(); k++) { D2D1_RECT_F o{x + 4, y + 4 + k * 24, x + w - 4, y + 28 + k * 24}; int t = AddHit(o, [] {}); P.hits[t].pad = [k](int what, float, float) { if (what == 2 && k < (int)Cx.offer.size()) { Cx.pick = k; CodeTake(); } }; if (k == Cx.pick || P.hot == t) Fill(o, 5, C(kAcc, k == Cx.pick ? .5f : .25f)); Text(Cx.offer[k], Cx.font, {o.left + 9, o.top + 3, o.right, o.bottom}, C(kText)); }
    }
}

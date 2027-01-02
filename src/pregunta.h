// Preguntas y avisos dentro de la propia ventana, con el mismo aspecto que el resto. Prompt() espera la respuesta, como un cuadro de Windows:
// devuelve el botón elegido (0 es el principal) o -1 si se cierra sin elegir. El último botón es siempre el que no hace nada.
static struct { bool on = false; int said = -1; std::wstring title, text; std::vector<std::wstring> buttons; } Ak;
static void Answer(int k) { Ak.said = k; Ak.on = false; P.anim[L"pregunta"] = 0; P.hot = -1; Repaint(); }
static float AskTable(float x, float y, float w, float k, bool draw) {      // «tecla<tabulador>qué hace» en cada línea: se ve como una tabla. Devuelve lo que ocupa
    float from = y; for (size_t a = 0, e; a < Ak.text.size(); a = e + 1) {
        e = std::min(Ak.text.find(L'\n', a), Ak.text.size()); auto line = Ak.text.substr(a, e - a); auto t = line.find(L'\t'); if (t == line.npos) { y += 10; continue; }
        float h = std::max(26.f, Tall(line.substr(t + 1), P.wrap, w - 168) + 7); if (draw) { Text(line.substr(0, t), P.mid, {x, y, x + 160, y + h}, C(kLabel, k)); Text(line.substr(t + 1), P.wrap, {x + 168, y + 1, x + w, y + h}, C(kText, .86f * k)); } y += h;
    }
    return y - from;
}
static void DrawAsk() {
    P.hits.clear(); P.told.clear(); AddHit({0, 0, P.w, P.h}, [] {}); float k = To(L"pregunta", 1), w = std::min(500.f, P.w - 40), in = w - 56; bool table = Ak.text.find(L'\t') != Ak.text.npos; float th = table ? AskTable(0, 0, in, 0, false) : Tall(Ak.text, P.wrap, in), h = 28 + 30 + 12 + th + 26 + 40 + 24; Fill({0, 0, P.w, P.h}, 0, Raw(0, .55f * k));
    float x = (P.w - w) / 2, y = std::max(10.f, (P.h - h) / 2) + (1 - k) * 14; D2D1_RECT_F b{x, y, x + w, y + h}; for (int g = 10; g > 0; g--) Stroke({b.left - g, b.top - g + 5, b.right + g, b.bottom + g + 5}, 16.f + g, Raw(0, .07f * k), 2); Fill(b, 16, C(Blend(kInk, 0xFFFFFF, .09f), k)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 16, C(0xFFFFFF, .12f * k), 1);
    Text(Ak.title, P.head, {x + 28, y + 26, b.right - 28, y + 58}, C(kText, k)); if (table) AskTable(x + 28, y + 70, in, k, true); else Text(Ak.text, P.wrap, {x + 28, y + 70, b.right - 28, y + 72 + th}, C(kText, .82f * k));
    int n = (int)Ak.buttons.size(); float at = b.right - 28, by = b.bottom - 64; std::vector<D2D1_RECT_F> r(n); for (int i = n - 1; i >= 0; i--) { float bw = std::max(104.f, Width(Ak.buttons[i], P.mid) + 40); r[i] = {at - bw, by, at, by + 40}; at -= bw + 10; }
    for (int i = 0; i < n; i++) {      // en el orden del teclado: el principal, el primero
        int q = AddHit(r[i], [i] { Answer(i); }); float hot = To(L"resp" + std::to_wstring(i), P.hot == q ? 1.f : 0.f); if (!i) { FillAcc(r[i], 9, k); Fill(r[i], 9, C(0xFFFFFF, .12f * hot)); } else Fill(r[i], 9, C(0xFFFFFF, (.075f + .075f * hot) * k));
        Text(Ak.buttons[i], P.mid, {r[i].left, by + 10, r[i].right, by + 34}, C(i ? kText : kOn, k), CENTER); FocusRing(q, r[i], 9);
    }
}
static bool AskKey(WPARAM k) {      // con una pregunta abierta, el teclado es suyo
    if (!Ak.on) return false; int n = (int)Ak.buttons.size();
    if (k == VK_ESCAPE) Answer(-1);
    else if (k == VK_RETURN || k == VK_SPACE) { Answer(P.keys ? std::clamp(P.focus - 1, 0, n - 1) : 0); if (MSG c; k == VK_SPACE) PeekMessageW(&c, P.wnd, WM_CHAR, WM_CHAR, PM_REMOVE); }
    else if (k == VK_TAB || (k >= VK_LEFT && k <= VK_DOWN)) { bool back = k == VK_LEFT || k == VK_UP || (k == VK_TAB && GetKeyState(VK_SHIFT) < 0); P.focus = P.keys ? (P.focus - 1 + (back ? n - 1 : 1)) % n + 1 : back || n < 2 ? 1 : 2; P.keys = true; Repaint(); }
    else if (k == 'C' && GetKeyState(VK_CONTROL) < 0) ToClip(Ak.title + L"\r\n\r\n" + Ak.text);
    return true;
}
static int Prompt(const std::wstring& title, const std::wstring& text, const std::vector<std::wstring>& buttons) {
    int n = (int)buttons.size(); EndEdit(true);
    if (Ak.on || !P.wnd || !IsWindowVisible(P.wnd) || IsIconic(P.wnd)) {      // sin ventana a la vista, o con otra pregunta puesta, pregunta Windows
        int r = MessageBoxW(P.wnd, text.c_str(), title.c_str(), n == 1 ? MB_OK : (n == 2 ? MB_OKCANCEL : MB_YESNOCANCEL) | MB_ICONQUESTION); return r == IDOK || r == IDYES ? 0 : r == IDNO ? 1 : -1;
    }
    int focus = P.focus; bool keys = P.keys; P.menu.clear(); P.press = false; P.drag = nullptr; P.pad = nullptr; if (GetCapture() == P.wnd) ReleaseCapture();
    Ak.title = title; Ak.text = text; Ak.buttons = buttons; Ak.said = -1; Ak.on = true; P.anim[L"pregunta"] = 0; P.focus = 1; P.hot = -1; Stir(); Announce(title + L". " + text); Repaint(); if (GetForegroundWindow() != P.wnd) FlashWindow(P.wnd, TRUE);
    MSG m; while (Ak.on) { if (GetMessageW(&m, nullptr, 0, 0) <= 0) { Ak.on = false; PostQuitMessage(int(m.wParam)); break; } TranslateMessage(&m); DispatchMessageW(&m); if (!IsWindow(P.wnd)) { Ak.on = false; break; } }
    P.focus = focus; P.keys = keys; return Ak.said;
}

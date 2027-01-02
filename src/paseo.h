// Ir y volver: teclas de página, botones laterales del ratón, historial y barra de desplazamiento.
static struct { std::vector<int> back, fore; int at = -1; bool stepping = false; } Trail;
static void Tread() {      // apunta por dónde se va pasando, se llegue como se llegue
    if (P.page == Trail.at) return; if (Trail.at == PAGE_GALLERY) Leave_(); if (!std::exchange(Trail.stepping, false) && Trail.at >= 0 && Trail.at != PAGE_SETUP) { Trail.back.push_back(Trail.at); Trail.fore.clear(); if (Trail.back.size() > 40) Trail.back.erase(Trail.back.begin()); } Trail.at = P.page;
}
static bool Turn(bool forward) {      // como en un navegador
    if (!forward && !P.creator && P.page == PAGE_GALLERY && StepBack()) return true;      // primero, de una pantalla de la cuenta a la galería
    auto& from = forward ? Trail.fore : Trail.back; auto& to = forward ? Trail.back : Trail.fore; if (P.creator || P.page == PAGE_SETUP || from.empty()) return false;
    int page = from.back(); from.pop_back(); to.push_back(P.page); Trail.stepping = true; GoPage(page); return true;
}

// La barra de la derecha: se ve si hay más abajo, se agranda al acercarse y se puede arrastrar.
static struct { float top = 0, bottom = 0, at = 0, size = 0; bool on = false, near_ = false, held = false; float grip = 0; } Sb;
static void Scrollbar() {
    Sb.on = !P.creator && P.maxScroll > 1 && P.page != PAGE_SETUP; if (!Sb.on) { Sb.near_ = Sb.held = false; return; }
    Sb.top = std::max(P.clipTop, kTop) + 4; Sb.bottom = std::min(P.clipBottom, P.h) - 8; float all = Sb.bottom - Sb.top; if (all < 60) { Sb.on = false; return; }
    Sb.size = std::clamp(all * all / (all + P.maxScroll), 40.f, all); Sb.at = Sb.top + (all - Sb.size) * std::clamp(P.anim[L"desplaza"] / P.maxScroll, 0.f, 1.f);
    float k = To(L"barra", Sb.near_ || Sb.held ? 1.f : 0.f), x = P.barX + 3, w = 3 + 4 * k; if (k > .02f) Fill({x - w, Sb.top, x, Sb.bottom}, w / 2, C(0xFFFFFF, .06f * k)); Fill({x - w, Sb.at, x, Sb.at + Sb.size}, w / 2, C(0xFFFFFF, .24f + .22f * k));
}
static bool OnBar(float x, float y) { return Sb.on && P.menu.empty() && !P.drawer && !K_.on && !Bk.on && !Ak.on && x > P.barX - 9 && x < P.barX + 9 && y >= Sb.top && y <= Sb.bottom; }
static void DragBar(int what, float, float y) {
    if (!what) { Sb.held = true; Sb.grip = y >= Sb.at && y <= Sb.at + Sb.size ? y - Sb.at : Sb.size / 2; } if (what == 2) Sb.held = false;
    float free = Sb.bottom - Sb.top - Sb.size; if (Sb.on && free > 0) P.scroll = P.anim[L"desplaza"] = std::clamp((y - Sb.grip - Sb.top) / free, 0.f, 1.f) * P.maxScroll;
}
static bool PageKey(WPARAM k) {      // teclas que sirven en cualquier página. Solo sin cuadro de texto ni menú abiertos
    if (P.creator || P.page == PAGE_SETUP) return false; bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    if (ctrl && k >= '1' && k <= '7') { GoPage(int(k - '1')); return true; }
    if (ctrl && k == VK_TAB) { int n = P.page > PAGE_ABOUT ? 0 : P.page; GoPage((n + (shift ? 6 : 1)) % 7); return true; }
    if (ctrl && k == 'F') { if (P.page != PAGE_HOME && P.page != PAGE_GALLERY) GoPage(PAGE_HOME); StartField(P.page == PAGE_GALLERY ? L"#galeria" : L"#buscar"); return true; }
    if (ctrl && (k == VK_ADD || k == VK_OEM_PLUS)) { GrowBy(1); return true; } if (ctrl && (k == VK_SUBTRACT || k == VK_OEM_MINUS)) { GrowBy(-1); return true; } if (ctrl && (k == '0' || k == VK_NUMPAD0)) { GrowBy(0); return true; }
    if (k == VK_BACK || k == VK_BROWSER_BACK || k == VK_BROWSER_FORWARD) return Turn(k == VK_BROWSER_FORWARD);
    if (k == VK_PRIOR || k == VK_NEXT || k == VK_HOME || k == VK_END) {
        if (P.maxScroll <= 0) return false; float page = std::max(80.f, (std::min(P.clipBottom, P.h) - P.clipTop) * .85f);
        P.scroll = k == VK_HOME ? 0 : k == VK_END ? P.maxScroll : std::clamp(P.scroll + (k == VK_NEXT ? page : -page), 0.f, P.maxScroll); Repaint(); return true;
    }
    return false;
}

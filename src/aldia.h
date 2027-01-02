// ---------- Ponerse al día ----------
// Un clic y ya está: se baja, se comprueba, se cambia el programa y se abre solo en la misma página. Una tarjeta abajo dice por dónde va, y se puede
// seguir usando la ventana mientras tanto. Si la versión nueva no arranca en este PC, vuelve la de antes. Nunca se toca lo que hay en la biblioteca.
enum { UP_IDLE, UP_LOADING, UP_WAITING, UP_OPENING, UP_FAILED };
static struct { int phase = UP_IDLE, why = UP_OK; std::atomic<int> pct{0}, end{-1}; std::wstring v, moved; HANDLE stop = nullptr, born = nullptr; ULONGLONG at = 0; } U_;
static void UpStep(HWND w, UINT, UINT_PTR id, DWORD);
static void Update() {
    P.notice = 0; if (P.newer.empty()) P.newer = CfgGet(L"nueva", L""); if (!Newer(P.newer)) { GoPage(PAGE_SETTINGS, 5); LookNews(); return; }
#ifndef PRIVADO
    if (U_.phase != UP_IDLE && U_.phase != UP_FAILED) return; if (!U_.stop) U_.stop = CreateEventW(nullptr, TRUE, FALSE, nullptr); ResetEvent(U_.stop);
    U_.phase = UP_LOADING; U_.v = P.newer; U_.pct = 0; U_.end = -1; U_.moved.clear(); P.message.clear(); Announce(Tr(L"Bajando la versión ", L"Downloading version ") + U_.v);
    HANDLE h = CreateThread(nullptr, 0, [](void*) -> DWORD { int r = GetUpdate(U_.v, [](int p, void*) { if (p >= 0) U_.pct = std::min(p, 100); }, nullptr, U_.stop, U_.moved); U_.end = r; return 0; }, nullptr, 0, nullptr); if (h) CloseHandle(h); else U_.end = UP_NET;
    SetTimer(P.wnd, 78, 60, UpStep); Repaint();
#else
    Go(L"https://github.com/calviciemaster52/Light-Wallpapers/releases/latest");
#endif
}
static void UpFailed(int why) { U_.phase = UP_FAILED; U_.why = why; CfgSet(L"recien", L""); KillTimer(P.wnd, 78); Repaint(); }
static void UpStep(HWND w, UINT, UINT_PTR, DWORD) {
    Repaint();
    if (U_.phase == UP_LOADING) { int r = U_.end; if (r < 0) return; if (r == UP_STOPPED) { U_.phase = UP_IDLE; KillTimer(w, 78); Say(Tr(L"Cancelado. Sigues con la ", L"Cancelled. You keep ") + std::wstring(APP_VERSION) + L"."); return; } if (r != UP_OK && r != UP_MOVED) return UpFailed(r); U_.phase = UP_WAITING; }
    if (U_.phase == UP_WAITING) {      // lo que esté a medias se termina antes: reiniciar lo cortaría
        if (P.busy || !P.queue.empty() || Ak.on || !P.edit.empty()) return;
        CfgSet(L"recien", std::wstring(APP_VERSION) + L"|" + std::to_wstring(P.page <= PAGE_ABOUT ? P.page : PAGE_HOME) + L"|" + std::to_wstring(P.part)); U_.phase = UP_OPENING; U_.at = GetTickCount64();
        if (U_.moved.empty()) U_.born = Launch(L"--actualizado"); else { auto cmd = L"\"" + U_.moved + L"\" --instalar abrir"; STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{}; U_.born = CreateProcessW(U_.moved.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi) ? pi.hProcess : nullptr; if (U_.born) CloseHandle(pi.hThread); }
        if (U_.born) AllowSetForegroundWindow(GetProcessId(U_.born));
    }
    if (U_.phase != UP_OPENING || (U_.born && WaitForSingleObject(U_.born, 0) == WAIT_TIMEOUT && GetTickCount64() - U_.at < 30000)) return;
    // La nueva cierra esta ventana en cuanto arranca. Si se ha ido ella y esta sigue aquí, es que no funciona en este PC.
    DWORD code = 0; if (U_.born) { GetExitCodeProcess(U_.born, &code); if (code == STILL_ACTIVE) { TerminateProcess(U_.born, 1); WaitForSingleObject(U_.born, 3000); } CloseHandle(U_.born); U_.born = nullptr; } Log(L"Actualizar: la %s no ha arrancado (0x%08lX)", U_.v.c_str(), code);
    if (U_.moved.empty()) UndoUpdate(); CfgSet(L"fallida", U_.v); if (!Host()) if (HANDLE h = Launch(L"--silencio")) CloseHandle(h); UpFailed(UP_START);
}
static std::wstring UpWhy() {
    switch (U_.why) {
    case UP_NET: return Tr(L"Se ha cortado la conexión. Lo que tienes sigue igual.", L"The connection dropped. What you have is unchanged.");
    case UP_SPACE: return Tr(L"No queda sitio en el disco: libera unos 20 MB y prueba otra vez.", L"The disk is full: free about 20 MB and try again.");
    case UP_SIGN: return Tr(L"No lleva una firma buena y no la he puesto. Sigues con la tuya.", L"It has no valid signature, so I did not install it. You keep yours.");
    case UP_BAD: return Tr(L"Lo que ha llegado no es lo que se publicó. No lo he puesto.", L"What arrived is not what was published. I did not install it.");
    case UP_START: return Tr(L"No ha arrancado en este PC. He vuelto a poner la tuya.", L"It did not start on this PC. I put yours back.");
    default: return Tr(L"Windows no deja cambiar el programa. Puede ser el antivirus.", L"Windows will not let me replace the program. It may be your antivirus.");
    }
}
static void UpCard() {
    float show = To(L"aldia", U_.phase != UP_IDLE ? 1.f : 0.f); if (show < .01f) return; static std::wstring title, text; bool bad = U_.phase == UP_FAILED;
    if (U_.phase != UP_IDLE) {      // mientras se va, sigue diciendo lo mismo
        int p = U_.pct; title = bad ? Tr(L"No se ha podido poner la ", L"Could not install ") + U_.v : U_.phase == UP_LOADING ? Tr(L"Bajando la ", L"Downloading ") + U_.v + (p > 0 ? L" · " + std::to_wstring(p) + L" %" : L"") : U_.phase == UP_WAITING ? Tr(L"Lista. Termino lo que hay a medias y reinicio", L"Ready. Finishing what is running, then restarting") : Tr(L"Reiniciando…", L"Restarting…");
        text = bad ? UpWhy() : Tr(L"Se abre sola al acabar. Tus fondos y ajustes no se tocan.", L"It reopens by itself. Your wallpapers and settings stay as they are.");
    }
    float w = std::min(560.f, P.w - 40), x = (P.w - w) / 2, y = P.h - 18 - 76 * show; D2D1_RECT_F b{x, y, x + w, y + 76}; for (int g = 6; g > 0; g--) Stroke({b.left - g, b.top - g + 3, b.right + g, b.bottom + g + 3}, 16.f + g, Raw(0, .07f * show), 2);
    Fill(b, 16, C(Blend(kInk, 0xFFFFFF, Pale ? .6f : .08f), .98f * show)); Stroke({b.left + .5f, b.top + .5f, b.right - .5f, b.bottom - .5f}, 16, C(0xFFFFFF, .14f * show), 1);
    bool stop = U_.phase == UP_LOADING; float side = bad ? 232.f : stop ? 112.f : 18.f; Text(bad ? L"\xE783" : L"\xE896", P.icon, {x + 16, y + 17, x + 44, y + 46}, C(bad ? kRed : kGlow, show), CENTER);
    Text(title, P.mid, {x + 54, y + 13, b.right - side, y + 35}, C(kText, show)); Text(text, bad ? P.wrap : P.small_, {x + 54, y + 34, b.right - side, y + (bad ? 74 : 54)}, C(kDim, show));
    if (!bad) { D2D1_RECT_F q{x + 54, y + 60, b.right - 18, y + 64}; Fill(q, 2, C(0xFFFFFF, .14f * show)); float k = To(L"aldia_pct", U_.phase == UP_LOADING ? U_.pct / 100.f : 1.f); if (k > .01f) FillAcc({q.left, q.top, q.left + (q.right - q.left) * k, q.bottom}, 2, show); }
    if (stop) Button(L"\xE711", Tr(L"Parar", L"Stop"), {b.right - 106, y + 14, b.right - 16, y + 50}, false, [] { SetEvent(U_.stop); });
    if (bad) { Button(L"\xE72C", Tr(L"Reintentar", L"Try again"), {b.right - 226, y + 19, b.right - 104, y + 57}, true, Update); Button(L"\xE711", Tr(L"Dejarlo", L"Leave it"), {b.right - 98, y + 19, b.right - 14, y + 57}, false, [] { U_.phase = UP_IDLE; }); }
}
// Recién puesta: se vuelve a donde se estaba y se dice, una vez.
static void UpDone() {
    auto was = CfgGet(L"recien", L""); if (was.empty()) return; CfgSet(L"recien", L""); int page = PAGE_HOME, part = -1; auto v = was.substr(0, was.find(L'|')); if (v.size() < was.size()) swscanf_s(was.c_str() + v.size() + 1, L"%d|%d", &page, &part);
    if (!Newer(APP_VERSION, v.c_str())) return; if (page > PAGE_HOME && page <= PAGE_ABOUT) { P.page = page; if (part >= 0 && part < 6) P.part = part; } Say(Tr(L"Ya tienes la ", L"You now have ") + std::wstring(APP_VERSION) + Tr(L". Todo sigue en su sitio.", L". Everything is where you left it."));
}

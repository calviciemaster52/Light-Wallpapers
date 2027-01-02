// El decorado de la ventana, detrás de todo lo demás, y la onda que deja un clic. Es parte de panel.cpp.
// Solo se mueve mientras se usa la ventana: a los diez segundos sin tocarla se para con suavidad, y en Inicio nunca, que ahí ya se mueve tu fondo.
static float Breeze() {
    static double t = 20; static ULONGLONG was = 0; if (P.ghost) return float(t); ULONGLONG now = P.tick; double dt = std::min<ULONGLONG>(now - was, 50) / 1000.; was = now;
    bool go = P.motion && !Lively() && !P.rough && !P.creator && P.page != PAGE_HOME && P.active && now - P.touched < 10000; t += dt * To(L"brisa", go ? 1.f : 0.f); if (go) SetTimer(P.wnd, 12, 33, nullptr); return float(t);
}
static float Seed(int k, int n) { float v = std::sin(k * 127.1f + n * 311.7f) * 43758.547f; return v - std::floor(v); }
static void Dot(float x, float y, float r, D2D1_COLOR_F c) { P.br->SetColor(c); P.rt->FillEllipse({{x, y}, r, r}, P.br); }
static void Decor(int air) {
    float t = Breeze(), W = P.w, H = P.h, mx = P.at.x < 0 ? 0 : P.at.x / W - .5f, my = P.at.y < 0 ? 0 : P.at.y / H - .5f, lx = To(L"airex", mx), ly = To(L"airey", my), k = Pale ? 1.25f : 1.f;
    if (air == AIR_AURORA) for (int n = 0; n < 4; n++) Halo({W * (.5f + .44f * std::sin(t * (.10f + .035f * n) + n * 1.9f)) + lx * 60 * (n + 1), H * (.20f + .24f * std::cos(t * (.13f + .02f * n) + n * 2.3f)) + ly * 40}, W * (.36f + .05f * n), H * (.42f + .06f * (n & 1)), n & 1 ? Lit.b : Lit.a, (n & 1 ? .17f : .21f) * k);
    else if (air == AIR_STARS) {
        Halo({W * .78f + lx * 30, H * .12f}, W * .5f, H * .6f, Lit.a, .13f * k); Halo({W * .1f, H}, W * .45f, H * .5f, Lit.b, .10f * k);
        for (int n = 0; n < 110; n++) { float deep = .3f + .7f * Seed(n, 3), x = std::fmod(Seed(n, 1) * W + t * 2.4f * deep + W, W) + lx * 46 * deep, y = Seed(n, 2) * H + ly * 30 * deep, glow = .55f + .45f * std::sin(t * (.6f + 1.6f * Seed(n, 4)) + n); Dot(x, y, .5f + 1.1f * deep * deep, n % 7 ? C(0xFFFFFF, .62f * deep * glow) : Raw(Lit.a, .9f * deep * glow)); }
        float f = std::fmod(t, 9.f) / .9f; if (f < 1) { int n = int(t / 9); float x = W * (.15f + .6f * Seed(n, 7)) + f * 260, y = H * (.05f + .3f * Seed(n, 8)) + f * 110; for (int q = 0; q < 14; q++) Dot(x - q * 6.5f, y - q * 2.75f, 1.7f - q * .1f, C(0xFFFFFF, (1 - q / 14.f) * std::sin(f * 3.1416f) * .8f)); }      // una fugaz de vez en cuando
    } else if (air == AIR_WAVES) {
        Halo({W * .5f, H * 1.02f}, W * .8f, H * .7f, Lit.b, .13f * k); for (int n = 0; n < 4; n++) {
            Com<ID2D1PathGeometry> g; Com<ID2D1GeometrySink> s; if (FAILED(P.d2d->CreatePathGeometry(g.put())) || FAILED(g->Open(s.put()))) return; float y0 = H * (.58f + .11f * n) + ly * 16 * n, a = H * (.045f - .006f * n); s->BeginFigure({0, H}, D2D1_FIGURE_BEGIN_FILLED);
            for (float x = 0; x < W + 28; x += 28) s->AddLine({x, y0 + a * std::sin(x * (.0052f + .0011f * n) + t * (.34f + .11f * n) + n * 1.7f + lx) + a * .5f * std::sin(x * .0117f - t * .23f + n)}); s->AddLine({W, H}); s->EndFigure(D2D1_FIGURE_END_CLOSED); s->Close(); P.br->SetColor(Raw(Blend(Lit.a, Lit.b, n / 3.f), .085f * k)); P.rt->FillGeometry(g, P.br); }
    } else if (air == AIR_BUBBLES) {
        Halo({W * .2f, H * .1f}, W * .5f, H * .6f, Lit.a, .12f * k); Halo({W * .9f, H * .9f}, W * .5f, H * .6f, Lit.b, .12f * k);
        for (int n = 0; n < 22; n++) { float r = 10 + 46 * Seed(n, 1) * Seed(n, 5), up = H + 2 * r, y = H + r - std::fmod(Seed(n, 2) * up + t * (7 + 15 * Seed(n, 3)), up), x = Seed(n, 4) * W + 18 * std::sin(t * .4f + n) + lx * r, a = .11f * std::min(1.f, (y + r) / (H * .3f)); Dot(x, y, r, Raw(n & 1 ? Lit.a : Lit.b, a * k)); P.br->SetColor(C(0xFFFFFF, a * .9f)); P.rt->DrawEllipse({{x, y}, r, r}, P.br, 1); Dot(x - r * .35f, y - r * .38f, r * .13f, C(0xFFFFFF, a * 2)); }
    } else if (air == AIR_MESH) {
        float hz = H * .60f + ly * 14, cx = W * .5f - lx * 90; Halo({cx, hz}, W * .62f, H * .30f, Lit.b, .24f * k); P.br->SetColor(Raw(Lit.a, .20f * k)); for (int n = -16; n <= 16; n++) P.rt->DrawLine({cx + n * 18.f, hz}, {cx + n * W * .14f, H}, P.br, 1);
        float f = std::fmod(t * .22f, 1.f); for (int n = 0; n < 12; n++) { float z = (n + f) / 12, y = hz + (H - hz) * z * z; P.br->SetColor(Raw(Lit.a, .30f * k * std::min(1.f, z * 2.2f))); P.rt->DrawLine({0, y}, {W, y}, P.br, 1); } Ramp({0, hz - 1, W, hz + 1}, {0, 0}, {W, 0}, Raw(Lit.a, .5f), Raw(Lit.b, .5f));
    }
}
// Un clic deja una onda de luz dentro de lo que se ha pulsado.
static struct { D2D1_RECT_F r{}; D2D1_POINT_2F at{}; ULONGLONG t = 0; } Wave;
static void Splash(const Hit& h, float x, float y) { if (P.motion && !Lively() && !h.pad && !h.drag && (h.r.right - h.r.left) * (h.r.bottom - h.r.top) < P.w * P.h * .3f) Wave = {h.r, {x, y}, GetTickCount64()}; }
static void Ripple() {
    if (!Wave.t || P.ghost) return; float k = (GetTickCount64() - Wave.t) / 460.f; if (k >= 1) { Wave.t = 0; return; } P.moving = true; float out = 1 - (1 - k) * (1 - k), w = Wave.r.right - Wave.r.left, h = Wave.r.bottom - Wave.r.top, far_ = std::hypot(w, h) * (.15f + .95f * out); int a = int((1 - k) * 9) + 1;
    P.rt->PushAxisAlignedClip(Wave.r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); Halo(Wave.at, far_, far_, Pale ? kAcc : 0xFFFFFF, a * .024f); P.rt->PopAxisAlignedClip();
}

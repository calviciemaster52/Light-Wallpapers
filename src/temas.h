// El aspecto de la ventana: colores, claro u oscuro, decorado que se mueve, esquinas y cuánto se anima. Es parte de panel.cpp.
// Todo sale de unas pocas claves de config.ini, así que un estilo entero es un clic y se puede copiar a otro PC.
struct Hue { const wchar_t *es, *en; UINT a, b; };
static const Hue kHues[] = {      // el 0 toma la luz del fondo. El orden no cambia: se guarda el número
    {L"El de tu fondo", L"Your wallpaper's", 0, 0}, {L"Azul", L"Blue", 0x4A72F5, 0x8C66D7}, {L"Violeta", L"Violet", 0x8B5CF6, 0xB457D8}, {L"Rosa", L"Pink", 0xE0508F, 0xEB5095}, {L"Coral", L"Coral", 0xF0623A, 0xF55B5E}, {L"Verde", L"Green", 0x18B077, 0x4FC26A}, {L"Turquesa", L"Turquoise", 0x12A5C9, 0x4A8AE0}, {L"Plata", L"Silver", 0x8E99B4, 0xB6BED0},
    {L"Atardecer", L"Sunset", 0xFF7A45, 0xD6409F}, {L"Aurora", L"Aurora", 0x2FD6A3, 0x7C5CFF}, {L"Océano", L"Ocean", 0x1E88E5, 0x13C4B5}, {L"Cereza", L"Cherry", 0xE5384F, 0xA72BB8}, {L"Oro", L"Gold", 0xE0A73A, 0xC9692B}, {L"Lima", L"Lime", 0x9ACB2C, 0x2FB56A}, {L"Lavanda", L"Lavender", 0xA78BFA, 0xF0A6CA}, {L"Neón", L"Neon", 0x18E0FF, 0xFF2FD0},
    {L"Lava", L"Lava", 0xFF4B1F, 0xFFB01F}, {L"Bosque", L"Forest", 0x3E8E5A, 0x8FA53C}, {L"Hielo", L"Ice", 0x6CC5F0, 0xA9B8FF}, {L"Uva", L"Grape", 0x6D3BD6, 0x3A2FA8}, {L"Café", L"Coffee", 0xB07A4F, 0x7E5A45}, {L"Terminal", L"Terminal", 0x36E36B, 0x1FA34A}, {L"Chicle", L"Bubblegum", 0xFF6FB5, 0x6FC8FF}, {L"Medianoche", L"Midnight", 0x3D5AFE, 0x1B2A80}};
enum { HUE_OWN = 100 };      // los dos colores que elija cada uno
enum { INK_LIT, INK_BLACK, INK_GREY, INK_PALE, INK_WINDOWS, INK_TINT, INK_N };      // los tres primeros ya existían con estos números
enum { AIR_MIST, AIR_AURORA, AIR_STARS, AIR_WAVES, AIR_BUBBLES, AIR_MESH, AIR_NONE, AIR_N };
struct Style { const wchar_t *es, *en; int hue, ink, air, round; };
static const Style kStyles[] = {{L"De siempre", L"Classic", 0, INK_LIT, AIR_MIST, 0}, {L"Aurora boreal", L"Northern lights", 9, INK_TINT, AIR_AURORA, 0}, {L"Noche estrellada", L"Starry night", 23, INK_TINT, AIR_STARS, 0}, {L"Papel", L"Paper", 1, INK_PALE, AIR_NONE, 1}, {L"Neón", L"Neon", 15, INK_BLACK, AIR_MESH, 2}, {L"Atardecer", L"Sunset", 8, INK_TINT, AIR_WAVES, 0}, {L"Océano", L"Ocean", 10, INK_TINT, AIR_WAVES, 3}, {L"Terminal", L"Terminal", 21, INK_BLACK, AIR_NONE, 2}, {L"Chicle", L"Bubblegum", 22, INK_PALE, AIR_BUBBLES, 3}, {L"Lava", L"Lava", 16, INK_TINT, AIR_AURORA, 1}, {L"Oro negro", L"Black gold", 12, INK_BLACK, AIR_STARS, 1}, {L"Grafito", L"Graphite", 7, INK_GREY, AIR_NONE, 1}};

static UINT kAcc = 0x4A72F5, kAcc2 = 0x5B6CF8, kAcc3 = 0x3568F0, kLabel = 0xAAB7F4, kGlow = 0x8FA4FF, kPicked = 0x26356F, kInk = 0x0B0D14, kOn = 0xFEFFFE;      // la luz de la app: sale del fondo que tengas puesto, o del color que elijas. kOn: lo que se escribe encima
static UINT kDim = 0xA6ABBC; static const UINT kText = 0xF4F5F9, kGreen = 0x5BE49B, kRed = 0xF4735F;
static bool Pale = false; static float kRound = 1;      // Pale: ventana clara. Toda la app pide los colores pensando en oscuro; aquí se da la vuelta a los neutros y nada más tiene que saberlo
static D2D1_COLOR_F Raw(UINT rgb, float a = 1) { return D2D1::ColorF(rgb, a); }      // tal cual: sombras, muestras de color y lo que elige el usuario
static UINT Flip(UINT c) {
    if (c == kOn || c == kPicked || c == kLabel || c == kGlow) return c; if (c == kGreen) return 0x15814A; if (c == kRed) return 0xC0392B; int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, x = std::max({r, g, b}), n = std::min({r, g, b}); if (x - n > 0x26) return c; int d = 255 - x - n; return UINT(r + d) << 16 | UINT(g + d) << 8 | UINT(b + d);      // misma tinta, luz contraria
}
static D2D1_COLOR_F C(UINT rgb, float a = 1) { return D2D1::ColorF(Pale ? Flip(rgb) : rgb, a); }
static UINT Blend(UINT a, UINT b, float t) { UINT r = 0; for (int s : {16, 8, 0}) r |= UINT((a >> s & 255) * (1 - t) + (b >> s & 255) * t + .5f) << s; return r; }
static float Shine(UINT c) { auto f = [](UINT v) { float x = v / 255.f; return x <= .04f ? x / 12.92f : std::pow((x + .055f) / 1.055f, 2.4f); }; return .2126f * f(c >> 16 & 255) + .7152f * f(c >> 8 & 255) + .0722f * f(c & 255); }
static UINT Hsl(float h, float s, float l) { auto f = [&](float n) { float k = std::fmod(n + h / 30, 12.f), a = s * std::min(l, 1 - l); return UINT((l - a * std::max(-1.f, std::min({k - 3, 9 - k, 1.f}))) * 255 + .5f); }; return f(0) << 16 | f(8) << 8 | f(4); }

static struct { UINT a = 0x4A72F5, b = 0x8B5CF6, toA = 0x4A72F5, toB = 0x8B5CF6; float at = 1; std::wstring from; } Lit;
static bool Stark() { HIGHCONTRASTW h{sizeof h}; return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof h, &h, 0) && (h.dwFlags & HCF_HIGHCONTRASTON); }      // contraste alto de Windows
static int Ink() { return std::clamp(CfgInt(L"tinta", 0), 0, INK_N - 1); } static int Air() { return std::clamp(CfgInt(L"ambiente", 0), 0, AIR_N - 1); } static int Lively() { return std::clamp(CfgInt(L"viveza", 0), 0, 2); }      // Lively: 0 viva, 1 tranquila, 2 quieta
static UINT Own_(const wchar_t* key, UINT def) { return UINT(std::clamp(CfgInt(key, int(def)), 0, 0xFFFFFF)); }
static void Dye(UINT a, UINT b) {      // reparte los dos colores por toda la ventana
    static const float rounds[] = {1, .5f, 0, 1.7f}; kRound = rounds[std::clamp(CfgInt(L"esquinas", 0), 0, 3)]; int k = Ink(); if (k == INK_WINDOWS) k = DarkMode() ? INK_LIT : INK_PALE; bool stark = Stark(); Pale = k == INK_PALE && !P.creator && !stark;      // Light Creator siempre oscuro: los colores del dibujo se juzgan mejor
    Lit.a = a; Lit.b = b; kAcc = a; kAcc2 = Blend(a, 0xFFFFFF, .10f); kAcc3 = Blend(a, b, .55f); kDim = 0xA6ABBC; kLabel = Blend(a, 0xFFFFFF, .62f); kGlow = Blend(a, 0xFFFFFF, .42f);
    kInk = k == INK_BLACK ? Blend(0x000000, a, .012f) : k == INK_GREY ? Blend(0x16181E, a, .012f) : k == INK_TINT ? Blend(0x07080D, Blend(a, b, .25f), .13f) : Blend(0x090A0F, a, Pale ? .03f : .055f); kPicked = Blend(kInk, a, .42f); kOn = Shine(Blend(kAcc2, kAcc3, .5f)) > .36f ? 0x0B0D13 : 0xFEFFFE;
    if (Pale) { kLabel = Blend(a, 0, .30f); while (Shine(kLabel) > .17f) kLabel = Blend(kLabel, 0, .12f); kGlow = Blend(a, 0, .12f); while (Shine(kGlow) > .26f) kGlow = Blend(kGlow, 0, .10f); kPicked = Blend(0xF2F3F8, a, .32f); kDim = 0x9DA2B3; } if (stark) { kInk = 0; kDim = 0xFFFFFF; kLabel = kGlow = 0xFFFF00; kRound = 1; }
}
// Sobre una foto manda la foto: la portada y lo que va encima se pintan como en oscuro aunque la ventana sea clara.
struct Dusk { UINT label = kLabel, glow = kGlow, dim = kDim, picked = kPicked; bool was = Pale; Dusk(bool on = true) { if (!(was = was && on)) return; Pale = false; kLabel = Blend(kAcc, 0xFFFFFF, .62f); kGlow = Blend(kAcc, 0xFFFFFF, .42f); kDim = 0xA6ABBC; kPicked = Blend(kInk, kAcc, .42f); } ~Dusk() { if (!was) return; Pale = true; kLabel = label; kGlow = glow; kDim = dim; kPicked = picked; } };
static float HeroEnd = 0;      // hasta dónde llega la portada, en Inicio
static bool Light(const std::wstring& id, UINT& a, UINT& b);
static void Theme() {      // se llama al abrir, al cambiar de fondo y al elegir color; el cambio se funde poco a poco
    int k = CfgInt(L"tema", 0); UINT a, b; if (k == HUE_OWN) { a = Own_(L"tema_a", 0x4A72F5); b = Own_(L"tema_b", 0xE0508F); } else { k = std::clamp(k, 0, (int)std::size(kHues) - 1); a = kHues[k].a; b = kHues[k].b; if (!k && !Light(P.current, a, b)) { a = 0x5B7CFA; b = 0x9A5CF6; } }
    if (a == Lit.toA && b == Lit.toB) return; Lit.toA = a; Lit.toB = b; Lit.at = P.motion && P.painted ? 0.f : 1.f; if (Lit.at >= 1) Dye(a, b);
}

// La imagen o el vídeo principal de una escena de Wallpaper Engine. Es parte de importer.cpp.
// Una escena es un «scene.pkg»: una lista de archivos y, detrás, su contenido. Las texturas son «.tex»: una imagen corriente metida dentro, un MP4,
// o los puntos tal cual o comprimidos como los usa la gráfica (DXT), a veces también con LZ4. Nada de la escena se ejecuta. Es un archivo de
// internet: toda medida se comprueba contra lo que queda por leer antes de reservar memoria.
struct Bin {
    HANDLE f = INVALID_HANDLE_VALUE; ULONGLONG size = 0, at = 0, end = 0; bool ok = false;
    explicit Bin(const std::wstring& p) { f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); LARGE_INTEGER z{}; ok = f != INVALID_HANDLE_VALUE && GetFileSizeEx(f, &z); size = end = z.QuadPart; }
    ~Bin() { if (f != INVALID_HANDLE_VALUE) CloseHandle(f); } Bin(const Bin&) = delete; Bin& operator=(const Bin&) = delete;
    bool Get(void* p, size_t n) { if (!ok || at > end || n > end - at || n > 1u << 30) return ok = false; OVERLAPPED o{}; o.Offset = DWORD(at); o.OffsetHigh = DWORD(at >> 32); DWORD got = 0; ok = ReadFile(f, p, DWORD(n), &got, &o) && got == n; at += n; return ok; }
    int Int() { int v = 0; Get(&v, 4); return ok ? v : 0; }
    bool Magic(const char* s) { char b[9]{}; return Get(b, 9) && !memcmp(b, s, 9); }
};
static bool Unlz4(const std::vector<BYTE>& in, std::vector<BYTE>& out) {      // out ya viene con su medida final
    size_t i = 0, o = 0, n = in.size(), m = out.size(); auto more = [&](size_t& len) { BYTE b = 255; while (b == 255) { if (i >= n) return false; b = in[i++]; len += b; if (len > m) return false; } return true; };
    while (i < n) { BYTE t = in[i++]; size_t len = t >> 4; if (len == 15 && !more(len)) return false; if (len > n - i || len > m - o) return false; memcpy(out.data() + o, in.data() + i, len); i += len; o += len; if (i >= n) break; if (n - i < 2) return false; size_t back = in[i] | in[i + 1] << 8; i += 2; if (!back || back > o) return false; len = t & 15; if (len == 15 && !more(len)) return false; len += 4; if (len > m - o) return false; for (size_t k = 0; k < len; k++, o++) out[o] = out[o - back]; }
    return o == m;
}
static void Undxt(const std::vector<BYTE>& in, int w, int h, bool one, std::vector<BYTE>& px) {      // DXT1 (one), o el color de DXT3 y DXT5; px: BGRA. «in» ya tiene la medida justa
    size_t at = 0; for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4, at += one ? 8 : 16) {
        auto p = in.data() + at + (one ? 0 : 8); int a = p[0] | p[1] << 8, b = p[2] | p[3] << 8, c[4][3]; for (int k = 0; k < 2; k++) { int v = k ? b : a; c[k][0] = (v & 31) * 255 / 31; c[k][1] = (v >> 5 & 63) * 255 / 63; c[k][2] = (v >> 11) * 255 / 31; }
        for (int k = 0; k < 3; k++) { bool four = !one || a > b; c[2][k] = four ? (2 * c[0][k] + c[1][k]) / 3 : (c[0][k] + c[1][k]) / 2; c[3][k] = four ? (c[0][k] + 2 * c[1][k]) / 3 : 0; }
        for (int j = 0; j < 4 && y + j < h; j++) for (int i = 0; i < 4 && x + i < w; i++) { auto q = &px[(size_t(y + j) * w + x + i) * 4]; auto v = c[p[4 + j] >> i * 2 & 3]; q[0] = BYTE(v[0]); q[1] = BYTE(v[1]); q[2] = BYTE(v[2]); q[3] = 255; }
    }
}
struct Skin { ULONGLONG at = 0, end = 0; int format = 0, flags = 0, w = 0, h = 0; double worth = 0; };
enum { TEX_GIF = 4, TEX_VIDEO = 32, FIF_MP4 = 35 };
static std::wstring OneSkin(Bin& f, const Skin& s, const std::wstring& out, IWICImagingFactory* wic, HANDLE cancel) {
    f.ok = true; f.at = s.at; f.end = s.end; char m[9]{}; if (!f.Get(m, 9) || memcmp(m, "TEXB000", 7) || m[8]) return L""; int ver = m[7] - '0', images = f.Int(), kind = -1; if (ver < 1 || ver > 4 || images < 1 || images > 100) return L""; if (ver >= 3) kind = f.Int(); if (ver == 4 && f.Int() == 1 && kind < 0) kind = FIF_MP4;
    int mips = f.Int(); if (!f.ok || mips < 1 || mips > 32) return L""; if (ver == 4 && kind == FIF_MP4) { f.Int(); f.Int(); char c = 1; for (int k = 0; k < 4096 && c; k++) if (!f.Get(&c, 1)) return L""; if (c) return L""; f.Int(); }
    int w = f.Int(), h = f.Int(); bool packed = ver > 1 && f.Int() == 1; int full = ver > 1 ? f.Int() : 0, bytes = f.Int(); if (!f.ok || w < 1 || h < 1 || w > 16384 || h > 16384 || size_t(w) * h > 64 << 20 || bytes < 1 || ULONGLONG(bytes) > f.end - f.at) return L"";
    if (kind == FIF_MP4) {      // el vídeo, tal cual y por trozos
        if (packed) return L""; auto to = out + L".mp4"; HANDLE o = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (o == INVALID_HANDLE_VALUE) return L""; std::vector<BYTE> b(1 << 20); bool ok = true; for (size_t left = bytes; left && ok; ) { size_t n = std::min(left, b.size()); DWORD did = 0; ok = !Stopped(cancel) && f.Get(b.data(), n) && WriteFile(o, b.data(), DWORD(n), &did, nullptr) && did == n; left -= n; } CloseHandle(o); if (!ok) DeleteFileW(to.c_str()); return ok ? to : L"";
    }
    if (bytes > 256 << 20 || (packed && (full < 1 || full > 272 << 20 || full / 255 > bytes))) return L""; std::vector<BYTE> d(bytes); if (!f.Get(d.data(), d.size())) return L""; if (packed) { std::vector<BYTE> u(full); if (!Unlz4(d, u)) return L""; d = std::move(u); } if (Stopped(cancel)) return L"";
    Com<IWICBitmapSource> src; Com<IWICStream> st; std::vector<BYTE> px;
    if (kind >= 0) { Com<IWICBitmapDecoder> dec; Com<IWICBitmapFrameDecode> fr; if (FAILED(wic->CreateStream(st.put())) || FAILED(st->InitializeFromMemory(d.data(), DWORD(d.size()))) || FAILED(wic->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, dec.put())) || FAILED(dec->GetFrame(0, fr.put())) || FAILED(fr->QueryInterface(IID_PPV_ARGS(src.put())))) return L""; }
    else {
        size_t blocks = size_t((w + 3) / 4) * ((h + 3) / 4), need = s.format == 0 ? size_t(w) * h * 4 : s.format == 7 ? blocks * 8 : s.format == 4 || s.format == 6 ? blocks * 16 : 0; if (!need || d.size() < need) return L"";
        if (s.format == 0) { px = std::move(d); for (size_t k = 0; k < need; k += 4) std::swap(px[k], px[k + 2]); } else { px.resize(size_t(w) * h * 4); Undxt(d, w, h, s.format == 7, px); } Com<IWICBitmap> b; if (FAILED(wic->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppBGR, w * 4, UINT(size_t(w) * h * 4), px.data(), b.put())) || FAILED(b->QueryInterface(IID_PPV_ARGS(src.put())))) return L"";
    }
    UINT W = 0, H = 0; if (FAILED(src->GetSize(&W, &H)) || size_t(W) * H > 64 << 20) return L""; Com<IWICBitmapClipper> cut; if ((UINT(s.w) < W || UINT(s.h) < H) && s.w > 0 && s.h > 0) { WICRect r{0, 0, int(std::min<UINT>(W, s.w)), int(std::min<UINT>(H, s.h))}; if (SUCCEEDED(wic->CreateBitmapClipper(cut.put())) && SUCCEEDED(cut->Initialize(src, &r))) { Com<IWICBitmapSource> c; if (SUCCEEDED(cut->QueryInterface(IID_PPV_ARGS(c.put())))) src = c; } }      // la textura puede llevar un margen hasta la siguiente potencia de dos
    auto to = out + L".jpg"; if (SaveJpg(wic, src, to)) return to; DeleteFileW(to.c_str()); return L"";
}
// Saca a «out» (sin extensión) la textura más grande que no sea un efecto. Vacío si no hay ninguna que valga.
static std::wstring SceneArt(const std::wstring& pkg, const std::wstring& out, HANDLE cancel) {
    Bin f(pkg); Com<IWICImagingFactory> wic; if (!f.ok || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put())))) return L""; auto word = [&](int most) { int n = f.Int(); std::string s; if (!f.ok || n < 0 || n > most) { f.ok = false; return s; } s.resize(n); if (n) f.Get(s.data(), n); return s; };
    if (word(64).rfind("PKGV", 0)) return L""; int count = f.Int(); if (!f.ok || count < 1 || count > 65536) return L""; struct Entry { std::string name; UINT at, len; }; std::vector<Entry> all; for (int k = 0; k < count; k++) { Entry e; e.name = word(1024); e.at = UINT(f.Int()); e.len = UINT(f.Int()); if (!f.ok) return L""; for (auto& c : e.name) c = char(tolower((unsigned char)c)); all.push_back(std::move(e)); }
    ULONGLONG base = f.at; std::vector<Skin> v; for (auto& e : all) {
        if (e.name.size() < 5 || e.name.compare(e.name.size() - 4, 4, ".tex") || base + e.at > f.size || e.len > f.size - base - e.at) continue; bool aside = false; for (auto x : {"mask", "effects/", "particle", "util/", "normal", "noise", "depth", "gradient", "flowmap"}) aside |= e.name.find(x) != e.name.npos; if (aside) continue;
        f.ok = true; f.at = base + e.at; f.end = f.at + e.len; if (!f.Magic("TEXV0005") || !f.Magic("TEXI0001")) continue; Skin s; s.format = f.Int(); s.flags = f.Int(); f.Int(); f.Int(); s.w = f.Int(); s.h = f.Int(); f.Int(); if (!f.ok || (s.flags & TEX_GIF) || s.w < 480 || s.h < 270 || s.w > 16384 || s.h > 16384) continue; s.at = f.at; s.end = f.end; s.worth = double(s.w) * s.h * (s.flags & TEX_VIDEO ? 4 : 1); v.push_back(s);
    }
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.worth > b.worth; }); for (size_t k = 0; k < v.size() && k < 6 && !Stopped(cancel); k++) if (auto r = OneSkin(f, v[k], out, wic, cancel); !r.empty()) return r; return L"";
}

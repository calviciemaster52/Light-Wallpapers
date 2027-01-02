// Reproductor: dibuja el fondo. Vive solo mientras se ve el escritorio.
// Vídeo: archivo -> descodificador de la gráfica -> pantalla, sin copiar imágenes a la memoria principal.
#include "common.h"
#include <d3d11_4.h>
#include <d2d1_1.h>
#include <dxgi1_3.h>
#include <dxgi1_6.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <utility>
#include <memory>
#include "gen/pantalla_vs.h"
#include "gen/video_ps.h"
#include "gen/video_escalar_ps.h"
#include "gen/ondas_fondo_ps.h"
#include "gen/ondas_vs.h"
#include "gen/punto_ps.h"
#include "gen/cosmos_fondo_ps.h"
#include "gen/cosmos_galaxia_ps.h"
#include "gen/cosmos_fondo_vs.h"
#include "gen/cosmos_vs.h"
#include "gen/aurora_ps.h"
#include "gen/esfera_vs.h"
#include "gen/esfera_fondo_ps.h"
#include "gen/lluvia_vs.h"
#include "gen/lluvia_fondo_ps.h"
#include "gen/video_reducir_ps.h"
#include "gen/imagen_ps.h"
#include "gen/imagen_escalar_ps.h"
#include "gen/imagen_reducir_ps.h"
#include "gen/difuso_ps.h"
#include "gen/franjas_ps.h"
#include "gen/velo_ps.h"
#include "gen/capa_vs.h"
#include "gen/capa_ps.h"
#include "gen/fondo_ps.h"
#include "gen/degradado_ps.h"
#include "gen/particulas_vs.h"
#include "gen/particulas_ps.h"
#include "gen/efecto_ps.h"
#include "gen/forma_ps.h"
#include "gen/emisor_vs.h"
#include "gen/emisor_ps.h"
#include "gen/objeto_vs.h"
#include "gen/objeto_ps.h"
#include "gen/mezcla_ps.h"
#include "gen/figuras_vs.h"
#include "gen/figuras_ps.h"
#include "gen/solido_vs.h"
#include "gen/sombra_vs.h"
#include "gen/solido_huesos_vs.h"
#include "gen/sombra_huesos_vs.h"
#include "gen/solido_ps.h"
#include "gen/cielo_ps.h"
#include "gen/cielo_amplia_ps.h"
#include "gen/suelo_vs.h"
#include "gen/suelo_ps.h"
#include "gen/retoque_ps.h"
#include "efectos_gen.h"
static int GenAt(int style) { int k = style > 34 ? style - 1 : style == 34 ? -1 : style; return k < (int)std::size(kGenCode) ? k : -1; }      // el tipo 34 es el hecho por ti; los de después son posteriores a la 7.3
#include <map>
#include <set>
#include "video.h"
#include "guion.h"
#include "taller.h"
#include "mundo.h"
#include "gen/musica_vs.h"
#include "gen/musica_ps.h"
#ifdef PRIVADO
#define PRIVADO_CABECERAS
#include "privado.h"
#undef PRIVADO_CABECERAS
#endif

#define TRY(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { Log(L"%hs:%d error 0x%08lX", __FUNCTION__, __LINE__, hr_); return false; } } while (0)
#include "escena3d.h"

#define CHECK(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { Log(L"%hs:%d error 0x%08lX", __FUNCTION__, __LINE__, hr_); return 1; } } while (0)

static const int kAhead = 3;      // imágenes que se dejan en cola de una vez: el procesador se despierta un tercio de las veces y la pantalla enseña lo mismo
static const float kStartTime = 20.f;   // instante de la imagen fija; así el arranque no da un salto

struct Consts { float T[4], UV[4], LIM[4], C[12], A[4], M[4], O[4], B[64]; };
struct LayerConsts { float R0[4], R1[4], Tin[4], Tin2[4], Q[4], Cv[4], Im[4], N[4], Z[36][4], E[6][4]; };
struct FilterConsts { float P[4], P2[4], K[4], S[4], X[4], Y[4], Z[4]; };

// Une en una sola cuenta el paso a RGB (K: tres filas de cuatro) y los ajustes de color del usuario.
static void Tint(const Look& l, const float K[12], float out[12]) {
    if (!l.any()) { std::copy(K, K + 12, out); return; }
    float a = l.hue * 3.14159265f / 100, c = std::cos(a), s = std::sin(a), sat = 1 + l.color / 100.f, k = 1 + l.contrast * .007f, gain = std::pow(2.f, l.light / 100.f) * k;
    const float H[9] = {.213f + c * .787f - s * .213f, .715f - c * .715f - s * .715f, .072f - c * .072f + s * .928f, .213f - c * .213f + s * .143f, .715f + c * .285f + s * .140f, .072f - c * .072f - s * .283f, .213f - c * .213f - s * .787f, .715f - c * .715f + s * .715f, .072f + c * .928f + s * .072f}, lum[3] = {.213f, .715f, .072f};
    for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) {
        float v = 0; for (int m = 0; m < 3; m++) { float q = 0; for (int n = 0; n < 3; n++) q += H[n * 3 + m] * (lum[n] * (1 - sat) + (n == i ? sat : 0)); v += q * K[m * 4 + j]; }
        out[i * 4 + j] = v * gain + (j == 3 ? .5f - .5f * k : 0);
    }
}
static const float kPlain[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};

static std::wstring Mark(const std::wstring& id) { WIN32_FILE_ATTRIBUTE_DATA a{}; return GetFileAttributesExW(TouchPath(id).c_str(), GetFileExInfoStandard, &a) ? L"|r" + std::to_wstring(a.ftLastWriteTime.dwLowDateTime) + L"-" + std::to_wstring(a.nFileSizeLow) : L""; }      // también cuentan sus retoques
static std::wstring Stamp(const std::wstring& id) {
    auto p = IsCreation(id) ? CreationPath(id.substr(7)) : id.rfind(L"video:", 0) == 0 ? VideoPath(id.substr(6)) : IsPicture(id) ? PosterPath(id, 0, 0) : L""; WIN32_FILE_ATTRIBUTE_DATA a{}; if (p.empty() || !GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a)) return p;
    return p + L"|" + std::to_wstring(a.ftLastWriteTime.dwLowDateTime) + L"|" + std::to_wstring(a.nFileSizeLow);
}
// Una superficie por pantalla. El lienzo es lo que ocupa el fondo entero: igual que la pantalla, o el conjunto si está repartido entre todas.
struct Surface {
    HWND wnd = nullptr; int mon = 0; UINT w = 0, h = 0, cw = 0, ch = 0; int x = 0, y = 0, fit = 0, fps = 30, every = 1; double hz = 60, k = 1, floor = 0; RECT rc{};      // floor: dónde empieza la barra de tareas
    Com<IDXGISwapChain2> swap; Com<ID3D11RenderTargetView> rtv; Com<ID3D11Texture2D> target; HANDLE latency = nullptr; Com<ID3D11ShaderResourceView> before;      // before: el fondo anterior, mientras se va
    bool Same(const Surface& o) const { return w == o.w && h == o.h && cw == o.cw && ch == o.ch && x == o.x && y == o.y && fit == o.fit && floor == o.floor; }
};
// Un contenido con todas las pantallas que lo muestran: se descodifica y se calcula una sola vez, así que van a la par sin coste.
struct Source { std::wstring id, stamp, touch; double hold = 0, speed = 1; LONG mask = 0; HANDLE wake = nullptr, ready = nullptr; std::vector<Surface> out; PVOID volatile next = nullptr, dress = nullptr; volatile LONG turn = 0, landed = 0; bool ears = true; };      // stamp: qué archivo es y de cuándo; touch: lo mismo de sus retoques

static struct {
    HWND host; HANDLE quit, media = nullptr; std::vector<Source> src, plan; bool multi = false; struct Lock { CRITICAL_SECTION s; Lock() { InitializeCriticalSection(&s); } } cs;
    volatile LONG hidden = 0, frames = 0, resumeUs = 0, late = 0, pending = 0; volatile LONGLONG wokeAt = 0;
    Com<ID3D11Device> dev; Com<ID3D11DeviceContext> ctx; bool slow = false, decodes = false, demo = false; ID2D1Multithread* outer = nullptr; int depth = 0;
    SoundLink link{}; Source* voice = nullptr; volatile LONG thrift = 0; volatile LONG tuned = 1, mouse = 1, style = 0, tint = 0; bool saver = false, raised = false; int alpha = 255; ULONGLONG born = 0; POINT rest{};
} G;
static void ReadFx() { G.mouse = CfgInt(L"raton", 1); G.style = CfgInt(L"musica", 1) ? CfgInt(L"barras", 0) : 0; G.tint = CfgInt(L"tono", 0); SYSTEM_POWER_STATUS p; G.thrift = CfgInt(L"bateria", 1) == 2 && GetSystemPowerStatus(&p) && (p.ACLineStatus == 0 || p.SystemStatusFlag == 1); InterlockedIncrement(&G.tuned); }
// Varios contenidos, o el siguiente mientras se prepara, comparten gráfica y se turnan solo mientras dibujan. Con uno no hay nada que esperar.
// Dentro de una ventana la gráfica también la usa Direct2D: outer es su candado.
struct Turn { Turn() { EnterCriticalSection(&G.cs.s); if (!G.depth++ && G.outer) G.outer->Enter(); } ~Turn() { if (!--G.depth && G.outer) G.outer->Leave(); LeaveCriticalSection(&G.cs.s); } };

// Los programas de la gráfica se guardan una sola vez para todos los dibujantes, no uno por cada vista.
static struct ShaderBox { SRWLOCK lock = SRWLOCK_INIT; ID3D11Device* of = nullptr; std::map<int, Com<ID3D11PixelShader>> fx; Com<ID3D11PixelShader> ps[10]; Com<ID3D11VertexShader> vs[6];
    void Clear() { fx.clear(); for (auto& p : ps) p.reset(); for (auto& v : vs) v.reset(); of = nullptr; } void For(ID3D11Device* d) { if (of != d) { Clear(); of = d; } } } Sh;
static POINT Cursor() { POINT p{}; GetCursorPos(&p); return p; }
struct Renderer {
    Com<ID3D11Device> dev; Com<ID3D11DeviceContext> ctx;
    Com<ID3D11RenderTargetView> rtv; Com<ID3D11Texture2D> target;
    Com<ID3D11VertexShader> vsFull, vsPts; Com<ID3D11PixelShader> psBack, psPts, psVideo, psVideoUp;
    Com<ID3D11Buffer> cb; Com<ID3D11SamplerState> samp; Com<ID3D11BlendState> add; Com<ID3D11RasterizerState> ras;
    Com<ID3D11ShaderResourceView> galaxy, photo; bool isPicture = false, live = false, lively = true;
    Com<ID3D11PixelShader> psSmall, psBlur, psBars, psMusic; Com<ID3D11VertexShader> vsMusic; Com<ID3D11BlendState> over; Com<ID3D11RasterizerState> cut; Com<ID3D11RenderTargetView> tinyRt[2]; Com<ID3D11ShaderResourceView> tiny[2];
    Look look; float base[12], color[12]; LONG tuned = 0; double mx = 0, my = 0, mz = 0; float mouse[3]{}, ground = 0; double length = 0; LONGLONG at = 0;
#ifdef PRIVADO
#define PRIVADO_MIEMBROS
#include "privado.h"
#undef PRIVADO_MIEMBROS
#endif
    int fit = 0; float vx = 0, vy = 0;      // dónde cae el lienzo respecto a la pantalla que se dibuja
    UINT W = 0, Hh = 0, points = 0; bool isVideo = false, slow = false, cpu = false, decodes = false; float scale = 1;
    // vídeo
    Com<IMFDXGIDeviceManager> mgr; Com<IMFSourceReader> reader; Com<IMFSample> held; std::unique_ptr<Reel> reel; std::wstring film; bool plainRead = false;
    UINT visW = 0, visH = 0, offX = 0, offY = 0; double fps = 30; int stride = 1;
    bool soft = false, primed = false, lone = false; int turn = 0, seen = 0; bool hdr = false; Com<ID3D11Texture2D> upload; std::vector<BYTE> even; UINT frameSlice = 0;
    ID3D11Texture2D* srvTex = nullptr; std::vector<Com<ID3D11ShaderResourceView>> srvs; UINT texW = 0, texH = 0;

    bool Device() {
        if (G.dev) { dev = G.dev; ctx = G.ctx; slow = G.slow; decodes = G.decodes; }
        else {
            UINT fl = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS, video = D3D11_CREATE_DEVICE_VIDEO_SUPPORT;      // también con una escena: el siguiente puede ser un vídeo
            // De más a menos: gráfica con vídeo, gráfica sin él y, si no hay gráfica, el procesador.
            D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0}; HRESULT hr = E_FAIL;
            bool noGpu = cpu || GetEnvironmentVariableW(L"FONDO_SIN_GRAFICA", nullptr, 0) > 0;
            // En un portátil con dos gráficas: 1, la que menos gasta; 2, la más potente. Sin elegir, la de la pantalla principal.
            Com<IDXGIFactory6> f6; Com<IDXGIAdapter1> card; if (int like = CfgInt(L"grafica", 0); like && !noGpu && SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(f6.put()))) && SUCCEEDED(f6->EnumAdapterByGpuPreference(0, like == 2 ? DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE : DXGI_GPU_PREFERENCE_MINIMUM_POWER, IID_PPV_ARGS(card.put()))))
                for (UINT extra : {video, 0u}) if (FAILED(hr)) { hr = D3D11CreateDevice(card, D3D_DRIVER_TYPE_UNKNOWN, nullptr, fl | extra, want, 3, D3D11_SDK_VERSION, dev.put(), nullptr, ctx.put()); decodes = extra != 0; }
            for (auto [type, extra] : {std::pair{D3D_DRIVER_TYPE_HARDWARE, video}, {D3D_DRIVER_TYPE_HARDWARE, 0u}, {D3D_DRIVER_TYPE_WARP, 0u}})
                if (FAILED(hr) && !(noGpu && type == D3D_DRIVER_TYPE_HARDWARE)) { hr = D3D11CreateDevice(nullptr, type, nullptr, fl | extra, want, 3, D3D11_SDK_VERSION, dev.put(), nullptr, ctx.put()); slow = type == D3D_DRIVER_TYPE_WARP; decodes = extra != 0; }
            TRY(hr); G.dev = dev; G.ctx = ctx; G.slow = slow; G.decodes = decodes; if (G.multi) Shield();
        }
        Com<IDXGIDevice1> d1;
        if (!G.outer && SUCCEEDED(dev->QueryInterface(d1.put()))) { d1->SetMaximumFrameLatency(1); d1->SetGPUThreadPriority(-7); }
        D3D11_BUFFER_DESC bd{sizeof(Consts), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER};
        TRY(dev->CreateBuffer(&bd, nullptr, cb.put()));
        TRY(dev->CreateVertexShader(g_pantalla_vs, sizeof g_pantalla_vs, nullptr, vsFull.put()));
        std::copy(kPlain, kPlain + 12, base); std::copy(kPlain, kPlain + 12, color); return true;
    }
    void Shield() { Com<ID3D10Multithread> mt; if (SUCCEEDED(dev->QueryInterface(mt.put()))) mt->SetMultithreadProtected(TRUE); }      // solo cuando de verdad trabajan dos hilos con la gráfica
    bool Linear() { D3D11_SAMPLER_DESC s{D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP}; TRY(dev->CreateSamplerState(&s, samp.put())); return true; }
    void Paint(const Look& l) { look = l; Tint(l, base, color); }

    bool Blend(D3D11_BLEND dst) {
        D3D11_BLEND_DESC b{}; auto& r = b.RenderTarget[0];
        r.BlendEnable = TRUE; r.SrcBlend = r.SrcBlendAlpha = D3D11_BLEND_ONE; r.DestBlend = r.DestBlendAlpha = dst;
        r.BlendOp = r.BlendOpAlpha = D3D11_BLEND_OP_ADD; r.RenderTargetWriteMask = 7;
        TRY(dev->CreateBlendState(&b, add.put()));
        D3D11_RASTERIZER_DESC rd{D3D11_FILL_SOLID, D3D11_CULL_NONE}; TRY(dev->CreateRasterizerState(&rd, ras.put()));
        return true;
    }

    // Pinta la galaxia una sola vez en una textura. A media resolución: el gas es difuso y leerla cuesta la mitad.
    HRESULT Galaxy() {
        UINT w = std::max(1280, GetSystemMetrics(SM_CXSCREEN)) / 2, h = std::max(720, GetSystemMetrics(SM_CYSCREEN)) / 2; HRESULT hr;
        D3D11_TEXTURE2D_DESC d{w, h, 1, 1, DXGI_FORMAT_R10G10B10A2_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE};
        Com<ID3D11Texture2D> t; Com<ID3D11PixelShader> ps; D3D11_SAMPLER_DESC s{D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP};
        if (FAILED(hr = dev->CreateTexture2D(&d, nullptr, t.put())) || FAILED(hr = dev->CreateRenderTargetView(t, nullptr, rtv.put())) || FAILED(hr = dev->CreateShaderResourceView(t, nullptr, galaxy.put())) ||
            FAILED(hr = dev->CreateSamplerState(&s, samp.put())) || FAILED(hr = dev->CreatePixelShader(g_cosmos_galaxia_ps, sizeof g_cosmos_galaxia_ps, nullptr, ps.put()))) return hr;
        Turn turno; W = w; Hh = h; Begin({{0, float(w) / h, float(w), float(h)}}); ctx->PSSetShader(ps, nullptr, 0); ctx->Draw(3, 0);
        ctx->OMSetRenderTargets(0, nullptr, nullptr); return S_OK;
    }

    bool Scene(const std::wstring& name) {
#ifdef PRIVADO
        if (bool ok; Private(name, ok)) return ok;
#endif
        if (name == L"aurora") {
            scale = .5f;    // luz difusa: a media resolución no se nota y cuesta la cuarta parte
            TRY(dev->CreatePixelShader(g_aurora_ps, sizeof g_aurora_ps, nullptr, psBack.put()));
            return true;
        }
        const struct { const wchar_t* name; const BYTE *ps, *vs; size_t psn, vsn; UINT n; } all[] = {
            {L"ondas", g_ondas_fondo_ps, g_ondas_vs, sizeof g_ondas_fondo_ps, sizeof g_ondas_vs, 240 * 110}, {L"cosmos", g_cosmos_fondo_ps, g_cosmos_vs, sizeof g_cosmos_fondo_ps, sizeof g_cosmos_vs, 2600},
            {L"esfera", g_esfera_fondo_ps, g_esfera_vs, sizeof g_esfera_fondo_ps, sizeof g_esfera_vs, 5200}, {L"lluvia", g_lluvia_fondo_ps, g_lluvia_vs, sizeof g_lluvia_fondo_ps, sizeof g_lluvia_vs, 88 + 1500}};
        for (auto& s : all) if (name == s.name) { points = s.n; TRY(dev->CreatePixelShader(s.ps, s.psn, nullptr, psBack.put())); TRY(dev->CreateVertexShader(s.vs, s.vsn, nullptr, vsPts.put())); }
        if (!points) { Log(L"No existe la escena %s", name.c_str()); return false; }
        if (name == L"cosmos") { TRY(Galaxy()); TRY(dev->CreateVertexShader(g_cosmos_fondo_vs, sizeof g_cosmos_fondo_vs, nullptr, vsFull.put())); }
        TRY(dev->CreatePixelShader(g_punto_ps, sizeof g_punto_ps, nullptr, psPts.put()));
        return Blend(D3D11_BLEND_ONE);
    }

    void Colours(UINT32 m, bool full) {
        // Colores según lo que declara el vídeo; si no dice nada, lo habitual: BT.709 en alta definición y BT.601 por debajo.
        if (!m) m = visH >= 720 || visW >= 1280 ? MFVideoTransferMatrix_BT709 : MFVideoTransferMatrix_BT601;
        float kr = m == MFVideoTransferMatrix_BT709 ? .2126f : m == 4 || m == 5 ? .2627f : .299f, kb = m == MFVideoTransferMatrix_BT709 ? .0722f : m == 4 || m == 5 ? .0593f : .114f, kg = 1 - kr - kb, cs = full ? 1 : 255 / 224.f;
        float y0 = full ? 0 : 16 / 255.f, g = full ? 1 : 255 / 219.f, c0 = 128 / 255.f, rv = 2 * (1 - kr) * cs, gu = -2 * kb * (1 - kb) / kg * cs, gv = -2 * kr * (1 - kr) / kg * cs, bu = 2 * (1 - kb) * cs;
        float q[12] = {g, 0, rv, -g * y0 - rv * c0, g, gu, gv, -g * y0 - (gu + gv) * c0, g, bu, 0, -g * y0 - bu * c0}; std::copy(q, q + 12, base); Paint(look);
    }
    bool ReadFormat() {
        Com<IMFMediaType> t; TRY(reader->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, t.put()));
        UINT w = 0, h = 0; MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h);
        visW = w; visH = h; offX = offY = 0;
        MFVideoArea a; UINT32 got = 0;
        if (SUCCEEDED(t->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE, (UINT8*)&a, sizeof a, &got)) && a.Area.cx > 0) {
            visW = a.Area.cx; visH = a.Area.cy; offX = a.OffsetX.value; offY = a.OffsetY.value;
        }
        UINT n = 0, d = 0; MFGetAttributeRatio(t, MF_MT_FRAME_RATE, &n, &d);
        if (Tracing()) Log(L"formato: %ux%u, visible %ux%u en %u,%u, %u/%u por segundo", w, h, visW, visH, offX, offY, n, d);
        if (n && d) fps = double(n) / d;
        if (fps < 1 || fps > 480) fps = 30;
        UINT32 m = MFGetAttributeUINT32(t, MF_MT_YUV_MATRIX, 0); Colours(m, MFGetAttributeUINT32(t, MF_MT_VIDEO_NOMINAL_RANGE, 0) == MFNominalRange_0_255);
        srvTex = nullptr;
        return true;
    }

    // Por el camino corto si se puede. false: que lo intente Windows.
    bool Direct(const std::wstring& path) {
        if (!decodes || slow || !CfgInt(L"directo", 1) || !CfgIn(L"lector", path.substr(path.find_last_of(L'\\') + 1)).empty()) return false; auto e = std::make_unique<Reel>(); { Turn turno; if (!e->Open(path, dev, ctx)) return false; } auto& s = e->avc.sps[e->avc.active]; visW = e->w; visH = e->h; offX = s.cl; offY = s.ct; fps = std::abs(e->fps - std::round(e->fps)) < .02 ? std::round(e->fps) : e->fps; length = e->length; turn = 0; hdr = false;
        Colours(s.matrix == 1 ? MFVideoTransferMatrix_BT709 : s.matrix == 5 || s.matrix == 6 ? MFVideoTransferMatrix_BT601 : s.matrix == 9 || s.matrix == 10 ? 4 : 0, s.full); srvTex = nullptr; reel = std::move(e); if (Tracing()) Log(L"vídeo directo: %ux%u a %.2f, %u imágenes en memoria", visW, visH, fps, (UINT)reel->avc.pool.size()); return true;
    }
    bool Video(const std::wstring& path) {
        film = path; TRY(dev->CreatePixelShader(g_video_ps, sizeof g_video_ps, nullptr, psVideo.put())); TRY(dev->CreatePixelShader(g_video_escalar_ps, sizeof g_video_escalar_ps, nullptr, psVideoUp.put())); if (!plainRead && Direct(path)) return Linear();
        if (G.media) WaitForSingleObject(G.media, 5000); else TRY(MFStartup(MF_VERSION, MFSTARTUP_LITE));
        Com<ID3D10Multithread> mt; TRY(dev->QueryInterface(mt.put())); mt->SetMultithreadProtected(TRUE);
        Com<IMFAttributes> opts; TRY(MFCreateAttributes(opts.put(), 4));
        if (decodes) {
            UINT token; TRY(MFCreateDXGIDeviceManager(&token, mgr.put())); TRY(mgr->ResetDevice(dev, token));
            opts->SetUnknown(MF_SOURCE_READER_D3D_MANAGER, mgr); opts->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
            opts->SetUINT32(MF_SOURCE_READER_D3D11_BIND_FLAGS, D3D11_BIND_DECODER | D3D11_BIND_SHADER_RESOURCE);
        } else opts->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
        TRY(MFCreateSourceReaderFromURL(path.c_str(), opts, reader.put()));
        reader->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
        TRY(reader->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE));
        Com<IMFMediaType> nat; TRY(reader->GetNativeMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nat.put()));
        turn = (int)MFGetAttributeUINT32(nat, MF_MT_VIDEO_ROTATION, 0); UINT32 tf = MFGetAttributeUINT32(nat, MF_MT_TRANSFER_FUNCTION, 0); hdr = tf == 15 || tf == 16;     // PQ y HLG
        Com<IMFMediaType> t; TRY(MFCreateMediaType(t.put()));
        t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
        TRY(reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, t));
        TRY(ReadFormat());
        if (auto e = path.substr(path.find_last_of(L'.')); _wcsicmp(e.c_str(), L".mp4") && _wcsicmp(e.c_str(), L".mov") && _wcsicmp(e.c_str(), L".m4v")) {
            // WebM y MKV no dicen bien su cadencia: se mide con las marcas de tiempo de las primeras imágenes.
            Com<IMFSample> f; LONGLONG t0 = 0, t1 = 0; int n = 0; for (int i = 0; i < 13 && NextSample(f); i++) { if (!i) t0 = at; else if (at > t1) { t1 = at; n = i; } else break; } if (n > 3 && t1 > t0) { double v = n * 1e7 / (t1 - t0), w = std::round(v); fps = std::abs(v - w) < .25 ? w : v; if (Tracing()) Log(L"cadencia medida: %.2f", fps); }
            PROPVARIANT p; PropVariantInit(&p); p.vt = VT_I8; p.hVal.QuadPart = 0; f.reset(); seen = 0; TRY(reader->SetCurrentPosition(GUID_NULL, p));
        }
        PROPVARIANT pv; PropVariantInit(&pv); if (SUCCEEDED(reader->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &pv))) length = pv.uhVal.QuadPart / 1e7;
        return Linear();
    }

    // Una foto: se reduce una sola vez, con el mejor filtro de Windows, al tamaño justo al que se va a ver.
    bool Picture(const std::wstring& path, const std::vector<Surface>& to, double margin) {
        Com<IWICImagingFactory> f; Com<IWICBitmapDecoder> d; Com<IWICBitmapFrameDecode> b; Com<IWICFormatConverter> c; Com<IWICBitmapScaler> s; UINT w = 0, h = 0;
        TRY(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put()))); TRY(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put())); TRY(d->GetFrame(0, b.put())); TRY(b->GetSize(&w, &h)); if (!w || !h || double(w) * h > 4e8) return false;
        TRY(f->CreateFormatConverter(c.put())); TRY(c->Initialize(b, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
        double z = 0; for (auto& o : to) { double zx = double(o.cw) / w, zy = double(o.ch) / h; bool whole = o.fit == FIT_WHOLE || (o.fit == FIT_AUTO && !SameShape(w, h, o.cw, o.ch)); z = std::max(z, (whole ? std::min(zx, zy) : std::max(zx, zy)) * margin); }
        z = std::min({z, 1., 8192. / std::max(w, h)}); IWICBitmapSource* src = c; visW = std::max(1u, UINT(std::lround(w * z))); visH = std::max(1u, UINT(std::lround(h * z)));
        if (visW != w || visH != h) { TRY(f->CreateBitmapScaler(s.put())); if (FAILED(s->Initialize(c, visW, visH, WICBitmapInterpolationModeHighQualityCubic))) TRY(s->Initialize(c, visW, visH, WICBitmapInterpolationModeFant)); src = s; }
        std::vector<BYTE> px(size_t(visW) * visH * 4); TRY(src->CopyPixels(nullptr, visW * 4, UINT(px.size()), px.data())); texW = visW; texH = visH;
        D3D11_TEXTURE2D_DESC t{visW, visH, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE}; D3D11_SUBRESOURCE_DATA sd{px.data(), visW * 4}; Com<ID3D11Texture2D> tex; TRY(dev->CreateTexture2D(&t, &sd, tex.put())); TRY(dev->CreateShaderResourceView(tex, nullptr, photo.put()));
        TRY(dev->CreatePixelShader(g_imagen_ps, sizeof g_imagen_ps, nullptr, psVideo.put())); TRY(dev->CreatePixelShader(g_imagen_escalar_ps, sizeof g_imagen_escalar_ps, nullptr, psVideoUp.put())); return Linear();
    }

    // ---------- Creaciones: el fondo y, encima, las capas ----------
    struct Art { Com<ID3D11ShaderResourceView> v; float w = 1, h = 1; std::wstring shown; };
    struct Rt { Com<ID3D11Texture2D> t; Com<ID3D11RenderTargetView> r; Com<ID3D11ShaderResourceView> v; UINT w = 0, h = 0; };
    struct Pose { float x = .5f, y = .5f, s = 1, a = 0, op = 1; bool show = true; };
    struct Plan { bool truly = true, still = false, moves = false, mouse = false, clock = false, seconds = false, sounds = false, source = false, done = false; int up = -1; std::vector<std::pair<int, Prog>> code; Rt kept; };      // still: no cambia nunca; source: la de arriba se recorta con ella
    std::shared_ptr<const Creation> made; std::vector<Layer> now_; std::vector<Plan> plan; std::map<std::shared_ptr<const std::string>, Art> arts; std::map<int, Art> words; std::wstring clip; bool sample = false, trial = false, noBars = false; std::vector<LayerBox> boxes;      // clip: su vídeo de fondo; sample: hora de muestra; trial: vista previa del editor
    Rt temp[3], small_[2], back_, clipped; struct Baked { ID3D11RenderTargetView* key = nullptr; Rt rt; int n = 0; LONG tuned = -1; }; std::vector<Baked> baked; int fixed_ = 0; std::vector<int> head_; std::unique_ptr<Deep> deep;      // head_: qué capa dibuja cada figura 3D: su mundo o, si no hay ninguno debajo, la primera figura
    Com<ID3D11VertexShader> vsQuad, vsDust, vsWhole, vsEmit, vsModel; Com<ID3D11PixelShader> psQuad, psWall, psRamp, psDust, psFx, psShape, psEmit, psModel, psMix; static constexpr int psFilter = 0, psGen = 1000; Com<ID3D11Buffer> cbLayer, cbFilter; Com<ID3D11SamplerState> smooth; Com<ID3D11RasterizerState> both; Com<ID3D11BlendState> overAll, blends[4];
    bool Tools() {
        if (cbLayer) return true; const struct { Com<ID3D11PixelShader>* to; const BYTE* p; size_t n; } ps[] = {{&psQuad, g_capa_ps, sizeof g_capa_ps}, {&psWall, g_fondo_ps, sizeof g_fondo_ps}, {&psRamp, g_degradado_ps, sizeof g_degradado_ps}, {&psDust, g_particulas_ps, sizeof g_particulas_ps}, {&psFx, g_efecto_ps, sizeof g_efecto_ps}, {&psMusic, g_musica_ps, sizeof g_musica_ps}, {&psShape, g_forma_ps, sizeof g_forma_ps}, {&psEmit, g_emisor_ps, sizeof g_emisor_ps}, {&psModel, g_objeto_ps, sizeof g_objeto_ps}, {&psMix, g_mezcla_ps, sizeof g_mezcla_ps}};
        const struct { Com<ID3D11VertexShader>* to; const BYTE* p; size_t n; } vs[] = {{&vsWhole, g_pantalla_vs, sizeof g_pantalla_vs}, {&vsQuad, g_capa_vs, sizeof g_capa_vs}, {&vsDust, g_particulas_vs, sizeof g_particulas_vs}, {&vsMusic, g_musica_vs, sizeof g_musica_vs}, {&vsEmit, g_emisor_vs, sizeof g_emisor_vs}, {&vsModel, g_objeto_vs, sizeof g_objeto_vs}};
        { AcquireSRWLockExclusive(&Sh.lock); Sh.For(dev); bool ok = true; for (size_t i = 0; i < std::size(ps); i++) { if (!Sh.ps[i]) ok &= SUCCEEDED(dev->CreatePixelShader(ps[i].p, ps[i].n, nullptr, Sh.ps[i].put())); *ps[i].to = Sh.ps[i]; } for (size_t i = 0; i < std::size(vs); i++) { if (!Sh.vs[i]) ok &= SUCCEEDED(dev->CreateVertexShader(vs[i].p, vs[i].n, nullptr, Sh.vs[i].put())); *vs[i].to = Sh.vs[i]; } ReleaseSRWLockExclusive(&Sh.lock); if (!ok) return false; }
        D3D11_SAMPLER_DESC s{D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP}; s.MaxLOD = D3D11_FLOAT32_MAX; TRY(dev->CreateSamplerState(&s, smooth.put()));
        D3D11_RASTERIZER_DESC rd{D3D11_FILL_SOLID, D3D11_CULL_NONE}; TRY(dev->CreateRasterizerState(&rd, both.put())); D3D11_BUFFER_DESC bd{sizeof(LayerConsts), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER}; TRY(dev->CreateBuffer(&bd, nullptr, cbLayer.put())); bd.ByteWidth = sizeof(FilterConsts); TRY(dev->CreateBuffer(&bd, nullptr, cbFilter.put()));
        // Las cuatro fusiones que la gráfica hace por sí sola: normal, sumar, trama y multiplicar. Las demás leen lo que hay debajo.
        for (int k = 0; k < 5; k++) { D3D11_BLEND_DESC b{}; auto& r = b.RenderTarget[0]; r.BlendEnable = TRUE; r.SrcBlend = k == 3 ? D3D11_BLEND_DEST_COLOR : D3D11_BLEND_ONE; r.DestBlend = k == 2 ? D3D11_BLEND_INV_SRC_COLOR : D3D11_BLEND_INV_SRC_ALPHA; r.SrcBlendAlpha = D3D11_BLEND_ONE; r.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; r.BlendOp = r.BlendOpAlpha = D3D11_BLEND_OP_ADD; r.RenderTargetWriteMask = k == 4 ? 15 : 7; TRY(dev->CreateBlendState(&b, k == 4 ? overAll.put() : blends[k].put())); }
        return Over();
    }
    bool Room(Rt& r, UINT w, UINT h) {
        if (r.t && r.w == w && r.h == h) return true; r = {}; D3D11_TEXTURE2D_DESC d{w, h, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE}; TRY(dev->CreateTexture2D(&d, nullptr, r.t.put())); TRY(dev->CreateRenderTargetView(r.t, nullptr, r.r.put())); TRY(dev->CreateShaderResourceView(r.t, nullptr, r.v.put())); r.w = w; r.h = h; return true;
    }
    // Sube una imagen con sus versiones reducidas: así se ve limpia a cualquier tamaño.
    bool Upload(const BYTE* px, UINT w, UINT h, Art& a) {
        Turn turno; D3D11_TEXTURE2D_DESC t{w, h, 0, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, 0, D3D11_RESOURCE_MISC_GENERATE_MIPS}; Com<ID3D11Texture2D> tex; TRY(dev->CreateTexture2D(&t, nullptr, tex.put()));
        ctx->UpdateSubresource(tex, 0, nullptr, px, w * 4, 0); TRY(dev->CreateShaderResourceView(tex, nullptr, a.v.put())); ctx->GenerateMips(a.v); a.w = float(w); a.h = float(h); return true;
    }
    bool Decode(const std::string& d, double limit, Art& a) {
        Com<IWICImagingFactory> f; Com<IWICStream> st; Com<IWICBitmapDecoder> de; Com<IWICBitmapFrameDecode> b; Com<IWICFormatConverter> c; Com<IWICBitmapScaler> s; UINT w = 0, h = 0; TRY(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put()))); TRY(f->CreateStream(st.put())); TRY(st->InitializeFromMemory((BYTE*)d.data(), (DWORD)d.size()));
        TRY(f->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, de.put())); TRY(de->GetFrame(0, b.put())); TRY(b->GetSize(&w, &h)); if (!w || !h || double(w) * h > 4e7) return false; TRY(f->CreateFormatConverter(c.put())); TRY(c->Initialize(b, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
        double z = std::min({1., limit / std::min(w, h), 8192. / std::max(w, h), std::sqrt(2 * limit * limit / (double(w) * h))}); IWICBitmapSource* src = c; if (z < .95) { w = std::max(1u, UINT(w * z)); h = std::max(1u, UINT(h * z)); TRY(f->CreateBitmapScaler(s.put())); TRY(s->Initialize(c, w, h, WICBitmapInterpolationModeFant)); src = s; }
        std::vector<BYTE> px(size_t(w) * h * 4); TRY(src->CopyPixels(nullptr, w * 4, UINT(px.size()), px.data())); return Upload(px.data(), w, h, a);
    }
    // Letras: las dibuja Windows en blanco una sola vez, y la gráfica las tiñe y las mueve. Se repiten solo cuando cambia el texto.
    bool Write(std::wstring s, const Layer& l, int px, Art& a) {
        for (size_t k; (k = s.find(L"\\n")) != s.npos;) s.replace(k, 2, L"\n"); auto face = l.font.empty() ? std::wstring(kFonts[int(l.v[V_FONT]) & 7]) : l.font; bool bold = l.v[V_BOLD] > .5f, it = l.v[V_ITALIC] > .5f; int gap = int(std::lround(l.v[V_SPACE] * px));
        auto key = s + L"|" + face + L"|" + std::to_wstring(px) + (bold ? L"b" : L"") + (it ? L"i" : L"") + std::to_wstring(gap); if (a.shown == key) return a.v; a.shown = key; a.v.reset(); if (s.empty()) return false; HDC dc = CreateCompatibleDC(nullptr); if (!dc) return false;
        HFONT f = CreateFontW(-px, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, it, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, face.c_str()); auto was = SelectObject(dc, f); SetTextCharacterExtra(dc, gap); RECT r{}; UINT how = DT_NOPREFIX | DT_CENTER; DrawTextW(dc, s.c_str(), -1, &r, DT_CALCRECT | how); int pad = px / 3 + 2, w = std::min<int>(r.right + pad * 2, 4096), h = std::min<int>(r.bottom + pad, 2048);
        BITMAPINFO bi{{sizeof(BITMAPINFOHEADER), w, -h, 1, 32}}; BYTE* p = nullptr; HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&p, nullptr, 0); bool ok = false;
        if (b) { auto wb = SelectObject(dc, b); SetTextColor(dc, RGB(255, 255, 255)); SetBkColor(dc, 0); r = {pad, pad / 2, w - pad, h}; DrawTextW(dc, s.c_str(), -1, &r, how | DT_NOCLIP); GdiFlush(); for (int i = 0; i < w * h; i++) p[i * 4 + 3] = p[i * 4 + 1]; ok = Upload(p, w, h, a); SelectObject(dc, wb); DeleteObject(b); }
        SelectObject(dc, was); DeleteObject(f); DeleteDC(dc); return ok;
    }
    double shortSide = 1080;      // hasta qué tamaño merece la pena guardar cada imagen
    const Art* Asset(int i) {
        if (i < 0 || i >= (int)made->assets.size()) return nullptr; auto& k = made->assets[i]; auto it = arts.find(k); if (it == arts.end()) { it = arts.emplace(k, Art{}).first; Decode(*k, shortSide * 1.3 * std::min(1., std::sqrt(12. / std::max<size_t>(12, made->assets.size()))), it->second);      // con muchas imágenes, cada una más pequeña: la memoria de la gráfica tiene un tope
            } return it->second.v ? &it->second : nullptr;
    }
    ID3D11PixelShader* Coded(int kind, const Code& c, int k) { AcquireSRWLockExclusive(&Sh.lock); Sh.For(dev); auto& p = Sh.fx[kind + k]; if (!p) dev->CreatePixelShader(c.p, c.n, nullptr, p.put()); auto r = p.p; ReleaseSRWLockExclusive(&Sh.lock); return r; }

    void Brew(const Layer& l) { if (int s = GenAt(l.style()); s >= 0) Coded(psGen, kGenCode[s], s); else Own(l.own); }
    // Qué capas cambian con el tiempo y cuáles no. Lo quieto se pinta una vez y se guarda.
    void Study() {
        kits.clear(); kit = {0, 0}; shownAt = -1e9f;        auto stale = [&](auto& m) { for (auto it = m.begin(); it != m.end();) it = std::find(made->assets.begin(), made->assets.end(), it->first) == made->assets.end() ? m.erase(it) : std::next(it); }; stale(arts); if (deep) { stale(deep->models); deep->wasAll.clear(); deep->wasShade.clear(); } owned_.clear();      // lo que ya no está en la creación no ocupa sitio
        auto& L = made->layers; now_ = L; { int most = 96; for (auto& l : now_) for (auto& x : l.fx) if (x.on && --most < 0) x.on = false; } if (!shop && std::any_of(L.begin(), L.end(), [](auto& l) { return !l.acts.empty(); })) shop = std::make_unique<Workshop>(); if (shop) shop->Take(L); plan.clear(); plan.resize(L.size()); baked.clear(); fixed_ = 0;
        for (size_t i = 0; i < L.size(); i++) { auto& l = L[i]; auto& p = plan[i]; auto v = l.v; if (l.parent) for (size_t k = 0; k < L.size(); k++) if (L[k].kind == LY_GROUP && L[k].uid == l.parent) p.up = int(k); for (auto& [pr, s] : l.code) { Prog g; if (Compile(s, g)) p.code.push_back({pr, std::move(g)}); }
            bool quiet = l.keys.empty() && v[V_MOVE] < .5f; p.mouse = v[V_DEPTH] > 0; p.sounds = v[V_BEAT] > 0; for (auto& [pr, g] : p.code) { quiet &= !g.flows; p.mouse |= g.moused; p.sounds |= g.heard; p.clock |= g.timed; p.seconds |= g.timed; }      // una fórmula que solo mira la hora no obliga a dibujar sin parar
            for (auto& x : l.fx) if (x.on) { if (!x.own) { quiet &= !kFx[x.id].live; continue; } if (auto o = Own(x.own)) { quiet &= !o->flows; p.sounds |= o->listens; p.mouse |= o->looks; } } int st = l.style(); if (shop) { auto s = shop->Of((int)i); quiet &= !s.touched; p.sounds |= s.listens; p.mouse |= s.looks; }
            switch (l.kind) { case LY_BACK: quiet &= st < 2 || st == 3 || st == 6 || st == 7; if (st == 3) for (auto& z : L) quiet &= z.kind != LY_ZONE; break; case LY_IMAGE: case LY_ADJ: case LY_GROUP: break; case LY_SHAPE: quiet &= st != 10 || v[V_SPEED] <= 0; break; case LY_GEN: if (GenAt(st) < 0) { if (auto o = Own(l.own)) { quiet &= !o->flows || v[V_SPEED] <= 0; p.sounds |= o->listens; p.mouse |= o->looks; } break; } quiet &= v[V_SPEED] <= 0; break; case LY_DRAW: break; case LY_WORLD: quiet &= !Alive3(l); break; case LY_SOLID: quiet &= !Alive3(l) && !(st == SO_MODEL && v[V_SPEED] > 0 && l.mask >= 0 && l.mask < (int)made->assets.size() && IsAlive(*made->assets[l.mask])); p.sounds |= v[V_BANDS] > 0; if (st == SO_TEXT && l.text.find(L'{') != l.text.npos) { p.clock = true; p.seconds |= EverySecond(l.text); } break; case LY_EFFECT: quiet &= st == 0 || st == 6 || st == 7; break; case LY_ZONE: break;
                case LY_TEXT: if (l.text.find(L'{') != l.text.npos) { p.clock = true; p.seconds |= EverySecond(l.text); } break; case LY_CLOCK: p.clock = true; p.seconds |= st == 1; break; case LY_MUSIC: p.sounds = true; break; default: quiet = false; }
            p.truly = !quiet; if (shop && shop->Of((int)i).touched) { auto alone = l; p.truly = Moves(alone); } p.moves = !quiet; p.still = quiet && !p.mouse && !p.sounds && !p.clock; if (v[V_CLIP] > .5f && i > 1) { size_t b = i - 1; while (b > 1 && (L[b].v[V_CLIP] > .5f || L[b].kind == LY_ZONE || L[b].kind == LY_GROUP)) b--; plan[b].source = true; } }
        for (size_t i = 0; i < L.size(); i++) for (int u = plan[i].up, n = 0; u >= 0 && n < 16; u = plan[u].up, n++) if (!plan[u].still) { plan[i].still = false; plan[i].moves |= plan[u].moves; plan[i].mouse |= plan[u].mouse; plan[i].sounds |= plan[u].sounds; plan[i].clock |= plan[u].clock; plan[i].seconds |= plan[u].seconds; }
        head_.assign(L.size(), -1); for (size_t i = 1, h = 0; i < L.size(); i++) { if (L[i].kind == LY_WORLD) h = i; else if (L[i].kind == LY_SOLID) { if (!h) h = i; head_[i] = int(h); auto &a = plan[h], &o = plan[i]; a.still &= o.still; a.moves |= o.moves; a.mouse |= o.mouse; a.sounds |= o.sounds; a.clock |= o.clock; a.seconds |= o.seconds; a.truly |= o.truly; } }
        while (fixed_ < (int)L.size() && plan[fixed_].still && !plan[fixed_].source) fixed_++; if (isVideo || (L[0].style() == 7)) fixed_ = 0;
    }
    static bool Alive3(const Layer& l) { auto v = l.v; int s = l.style(), f = int(v[V_FLOOR]), r = int(v[V_REPS]); return l.kind == LY_WORLD ? v[V_SPIN] != 0 || f == 5 || (f == 4 && v[V_SPEED] > 0) || s == 4 || ((s == 2 || s == 3) && v[V_SPEED] > 0) : v[V_SPIN] != 0 || (r && (v[V_ORBIT] != 0 || r == 8 || r == 10)); }
    static bool Moves(const Layer& l) {      // se mueve por sí sola, sin contar lo que le haga un guion
        if (!l.keys.empty() || l.v[V_MOVE] >= .5f) return true; for (auto& [pr, s] : l.code) { Prog g; if (Compile(s, g) && g.flows) return true; } for (auto& x : l.fx) if (x.on && kFx[x.id].live) return true; int st = l.style();
        switch (l.kind) { case LY_BACK: return st == 2 || st == 4 || st == 5; case LY_SHAPE: return st == 10 && l.v[V_SPEED] > 0; case LY_GEN: return l.v[V_SPEED] > 0; case LY_EFFECT: return !(st == 0 || st == 6 || st == 7); case LY_DUST: case LY_EMIT: case LY_MODEL: case LY_ZONE: return true; case LY_WORLD: case LY_SOLID: return Alive3(l); } return false;
    }
    // Segundos que se puede pasar sin dibujar nada. 0: hay movimiento.
    bool Resting() { POINT p; return !G.mouse || !GetCursorPos(&p) || (std::abs(p.x - mx) < .6 && std::abs(p.y - my) < .6 && mz > .995); }      // el ratón está parado y la imagen ya le ha alcanzado
    bool Chasing() { if (Resting()) return false; if (top && top->Chasing()) return true; if (made) for (auto& p : plan) if (p.mouse) return true; return false; }      // algo sigue al ratón y el ratón se mueve: entonces cada imagen se prepara en el último momento
    double Calm(bool* watch = nullptr) {      // watch: hay algo pendiente del ratón
        if (live && G.style && G.link.heard.show > 0) return 0; if (isVideo ? !lone || (live && SoundState() > 1) : !made && !(isPicture && !lively)) return 0; if (top && top->Calm() <= 0) return 0; if (top) for (size_t i = 1; i < top->plan.size(); i++) if (top->plan[i].mouse) { if (watch && !Resting()) return 0; if (watch) *watch = true; } bool sound = G.link.heard.show > 0; double left = 3600; SYSTEMTIME t; GetLocalTime(&t); for (size_t i = 0; i < plan.size(); i++) { auto& p = plan[i]; if (p.still || (!i && lone) || made->layers[i].v[V_SHOW] < .5f) continue; if (p.moves && shop && !p.truly) { left = std::min(left, shop->Rest()); if (left <= 0) return 0; } else if (p.moves) return 0; if (p.sounds && sound) return 0; if (p.mouse) { if (!(watch ? Resting() : true)) return 0; if (watch) *watch = true; } if (!p.clock) continue; left = std::min(left, p.seconds ? 1.001 - t.wMilliseconds / 1000. : 60.01 - t.wSecond - t.wMilliseconds / 1000.); } if (top) left = std::min(left, top->Calm()); return left;
    }
    bool LoadMade(std::shared_ptr<const Creation> c, const std::vector<Surface>& to) {
        made = std::move(c); if (!made || made->layers.empty()) return false; if (!to.empty() && to[0].ch) { shortSide = 0; for (auto& o : to) shortSide = std::max(shortSide, std::max(double(o.ch), o.cw * .5625)); } if (!Tools()) return false; auto& b = made->layers[0]; isVideo = false;
        if (b.style() == 4 && OpenScene(b.text)) { if (!Scene(b.text)) return false; if (made->layers.size() > 1) scale = 1; }
        if (b.style() == 5 && !VideoPath(b.text).empty()) { if (!Video(VideoPath(b.text))) return false; isVideo = true; clip = b.text; }
        for (auto& l : made->layers) { if (l.asset >= 0) Asset(l.asset); if (l.mask >= 0 && l.kind != LY_SOLID) Asset(l.mask); if (l.kind == LY_GEN) Brew(l); for (auto& x : l.fx) if (x.on) { if (x.own) Own(x.own); else Coded(psFilter, kFxCode[x.id], x.id); } }      // todo listo antes de la primera imagen: luego no hay tirones
        Study(); return true;
    }
    static void Rgb(float v, float* to) { UINT c = UINT(v); to[0] = (c >> 16 & 255) / 255.f; to[1] = (c >> 8 & 255) / 255.f; to[2] = (c & 255) / 255.f; }
    // ---------- Guiones ----------
    std::unique_ptr<Workshop> shop; Com<ID3D11VertexShader> vsShape; Com<ID3D11PixelShader> psShape2; Com<ID3D11Buffer> cbOwn, shapeBuf; Com<ID3D11ShaderResourceView> shapeView; UINT shapeRoom = 0;
    long long toil = 0; std::set<std::string> owned_; const PixelShop::Made* Own(const std::shared_ptr<const Script>& s) { if (!s) return nullptr; if (!owned_.count(s->code)) { if (owned_.size() >= 16) return nullptr; owned_.insert(s->code); } return PixelShop::Get(dev, s->code); }      // el programa de un efecto propio; se compila una vez. Hasta 16 distintos en cada creación
    void OwnConsts(const Script& s, const PixelShop::Made& m, float t, float loop, const float g[4], const float g2[4]) {
        PixelShop::Consts o{}; auto& he = G.link.heard; SYSTEMTIME n; GetLocalTime(&n); const float head[8][4] = {{t, loop, float(W) / Hh, std::floor(t * 30)}, {live ? he.mix[0] : 0, live ? he.mix[1] : 0, live ? he.mix[2] : 0, live ? he.mix[3] : 0}, {mouse[0] * .5f + .5f, .5f - mouse[1] * .5f, 0, 0}, {float(n.wHour), float(n.wMinute), float(n.wSecond), 0}, {float(n.wDay), float(n.wMonth), float(n.wYear), float(n.wDayOfWeek)}, {float(W), float(Hh), 1.f / W, 1.f / Hh}, {g[0], g[1], g[2], g[3]}, {g2[0], g2[1], g2[2], g2[3]}}; memcpy(o.head, head, sizeof head);
        for (size_t i = 0; i < m.dials.size() && i < 24; i++) o.v[i / 4][i % 4] = s.Dial(m.dials[i].name, m.dials[i].value); if (live) std::copy(he.band, he.band + 64, &o.b[0][0]); if (!cbOwn) { D3D11_BUFFER_DESC bd{sizeof o, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER}; dev->CreateBuffer(&bd, nullptr, cbOwn.put()); } ctx->UpdateSubresource(cbOwn, 0, nullptr, &o, 0, 0); ID3D11Buffer* b = cbOwn; ctx->PSSetConstantBuffers(3, 1, &b);
    }
    // Cuántas copias caben antes de ahogar la gráfica. ration: pantallas enteras que quedan por pintar en esta imagen; r: lo que mide cada copia desde su centro, en píxeles
    float ration = 0; long long tris3 = 0; UINT Ration(UINT n, float r) { float each = std::min(1.f, 4 * r * r / (float(W) * Hh)); if (!(each > 0)) return n; n = UINT(std::min(float(n), std::max(0.f, ration) / each)); ration -= n * each; return n; }
    bool Shapes(const std::vector<guion::Shape>& v, const Consts& c, LayerConsts k, float op) {      // de una sola vez, sean diez o veinte mil
        if (v.empty()) return true; if (!vsShape) { TRY(dev->CreateVertexShader(g_figuras_vs, sizeof g_figuras_vs, nullptr, vsShape.put())); TRY(dev->CreatePixelShader(g_figuras_ps, sizeof g_figuras_ps, nullptr, psShape2.put())); } UINT n = UINT(v.size());
        if (n > shapeRoom) { shapeView.reset(); shapeRoom = std::max(256u, n + n / 2); D3D11_BUFFER_DESC d{shapeRoom * 48, D3D11_USAGE_DYNAMIC, D3D11_BIND_SHADER_RESOURCE, D3D11_CPU_ACCESS_WRITE}; TRY(dev->CreateBuffer(&d, nullptr, shapeBuf.put())); D3D11_SHADER_RESOURCE_VIEW_DESC q{}; q.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; q.ViewDimension = D3D11_SRV_DIMENSION_BUFFER; q.Buffer.NumElements = shapeRoom * 3; TRY(dev->CreateShaderResourceView(shapeBuf, &q, shapeView.put())); }
        D3D11_MAPPED_SUBRESOURCE m; TRY(ctx->Map(shapeBuf, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)); auto p = (float*)m.pData; for (auto& s : v) { const float q[12] = {float(s.kind), s.x, s.y, s.a, s.size, s.soft, s.turn * .0174533f, s.b, (s.color >> 16 & 255) / 255.f, (s.color >> 8 & 255) / 255.f, (s.color & 255) / 255.f, std::clamp(s.alpha, 0.f, 1.f)}; memcpy(p, q, sizeof q); p += 12; } ctx->Unmap(shapeBuf, 0);
        k.R1[0] = op; Put(c, k, vsShape, psShape2, true); ID3D11ShaderResourceView* sv = shapeView; ctx->VSSetShaderResources(1, 1, &sv); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->Draw(n * 6, 0); sv = nullptr; ctx->VSSetShaderResources(1, 1, &sv); return true;
    }
    ID3D11BlendState* mode = nullptr;      // cómo se junta con lo de debajo lo que se dibuje a continuación
    void Put(const Consts& c, const LayerConsts& k, ID3D11VertexShader* vs, ID3D11PixelShader* ps, bool blend, ID3D11ShaderResourceView* v = nullptr) {
        Begin(c); ctx->UpdateSubresource(cbLayer, 0, nullptr, &k, 0, 0); ID3D11Buffer* b = cbLayer; ctx->VSSetConstantBuffers(1, 1, &b); ctx->PSSetConstantBuffers(1, 1, &b); ctx->RSSetState(both); if (blend) ctx->OMSetBlendState(mode ? mode : over.p, nullptr, ~0u);
        ctx->VSSetShader(vs ? vs : vsWhole.p, nullptr, 0); ctx->PSSetShader(ps, nullptr, 0); ID3D11SamplerState* s = smooth; ctx->PSSetSamplers(0, 1, &s); ctx->PSSetShaderResources(0, 1, &v);
    }
    // Un paso de efecto o de fusión: de unas texturas a otra.
    void Pass(const FilterConsts& f, ID3D11PixelShader* ps, ID3D11RenderTargetView* to, std::initializer_list<ID3D11ShaderResourceView*> in, ID3D11BlendState* blend, float x, float y, UINT part = 1) {      // part: 2 a media resolución
        ID3D11ShaderResourceView* none[4]{}; ctx->PSSetShaderResources(0, 4, none); ctx->OMSetRenderTargets(1, &to, nullptr); D3D11_VIEWPORT v{x, y, float((W + part - 1) / part), float((Hh + part - 1) / part), 0, 1}; ctx->RSSetViewports(1, &v); ctx->RSSetState(both); ctx->OMSetBlendState(blend, nullptr, ~0u); ctx->UpdateSubresource(cbFilter, 0, nullptr, &f, 0, 0); ID3D11Buffer* b = cbFilter; ctx->PSSetConstantBuffers(2, 1, &b);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); ctx->VSSetShader(vsWhole, nullptr, 0); ctx->PSSetShader(ps, nullptr, 0); ID3D11SamplerState* s = smooth; ctx->PSSetSamplers(0, 1, &s); ctx->PSSetShaderResources(0, UINT(in.size()), in.begin()); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 4, none);
    }
    void Grab(Rt& to) {      // copia de lo que hay ya pintado en la pantalla, en las medidas del lienzo
        Com<ID3D11Resource> r; rtv->GetResource(r.put()); Com<ID3D11Texture2D> t; r->QueryInterface(t.put()); D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); if (!Room(to, W, Hh)) return; ID3D11RenderTargetView* no = nullptr; ctx->OMSetRenderTargets(1, &no, nullptr);
        int x = int(vx), y = int(vy); D3D11_BOX b{UINT(std::max(0, x)), UINT(std::max(0, y)), 0, UINT(std::min<int>(int(d.Width), x + int(W))), UINT(std::min<int>(int(d.Height), y + int(Hh))), 1}; if (b.right > b.left && b.bottom > b.top) ctx->CopySubresourceRegion(to.t, 0, UINT(std::max(0, -x)), UINT(std::max(0, -y)), 0, t, 0, &b);
    }
    Pose Own(const Layer& l, float m, float low, float mxx, float myy) {      // posición de una capa con su movimiento, sin contar su grupo
        auto v = l.v; float s = 1 + .16f * v[V_BEAT] * low, a = v[V_TURN] * .0174533f, x = v[V_X], y = v[V_Y], op = l.kind == LY_ADJ ? 1 : v[V_ALPHA], q = m * v[V_SPEED], g = v[V_SWING]; int mv = l.kind == LY_IMAGE || l.kind == LY_TEXT || l.kind == LY_CLOCK || l.kind == LY_SHAPE || l.kind == LY_MODEL || l.kind == LY_SOLID || l.kind == LY_GROUP ? int(v[V_MOVE]) : 0; if (l.kind == LY_SHAPE || l.kind == LY_MODEL) q = m;
        switch (mv) { case 1: y += .035f * g * std::sin(q * 1.1f); x += .010f * g * std::sin(q * .7f); break; case 2: a += .30f * g * std::sin(q * 1.2f); break; case 3: s *= 1 + .16f * g * std::sin(q * 1.6f); break; case 4: a += q * g * 1.2f; break;
            case 5: { float room = 1 + v[V_W] * 1.2f; x += q * g * .06f; x = x - std::floor((x + room / 2 - .5f) / room) * room; break; } case 6: x += .08f * g * std::cos(q * .8f); y += .142f * g * std::sin(q * .8f); break; case 7: op *= 1 - g * (.5f - .5f * std::cos(q * 1.1f)); break;
            case 8: y -= .12f * g * std::abs(std::sin(q * 2)); break; case 9: x += .012f * g * std::sin(q * 41) * std::sin(q * 7.3f); y += .02f * g * std::sin(q * 37 + 1) * std::sin(q * 5.1f); break; case 10: { float w = .5f * g * std::sin(q * 1.5f); a += w; x -= std::sin(w) * .10f; y -= (1 - std::cos(w)) * .18f; break; } case 11: x += .10f * g * std::sin(q * .8f); y += .08f * g * std::sin(q * 1.6f); break; }
        x += mxx * v[V_DEPTH] * .028f; y -= myy * v[V_DEPTH] * .05f; return {x, y, s, a, op, v[V_SHOW] > .5f};
    }
    std::wstring Faults() { if (!made) return {}; long long all = 0; for (auto& l : made->layers) { if (l.own && l.kind == LY_GEN && GenAt(l.style()) < 0) all += PixelShop::Cost(l.own->code); for (auto& x : l.fx) if (x.on && x.own) all += PixelShop::Cost(x.own->code); } if (all > PixelShop::kMost) return Tr(L"Entre todos los efectos propios piden demasiado a la gráfica: los últimos no se dibujan", L"Together, the custom effects ask too much of the graphics card: the last ones are not drawn"); if (shop) if (auto f = shop->Fault(); !f.empty()) return f; for (auto& l : made->layers) { if (l.own && l.kind == LY_GEN && GenAt(l.style()) < 0) if (auto f = PixelShop::Why(l.own->code); !f.empty()) return f; for (auto& x : l.fx) if (x.on && x.own) if (auto f = PixelShop::Why(x.own->code); !f.empty()) return f; } return {}; }
    void DrawMade(double t) {
        ration = 150; tris3 = slow ? 400000 : 5000000; int heavy = 24;      // topes de toda la imagen, no de cada capa
        float ch = std::max(float(Hh), W * .5625f), cw = ch / .5625f, cx = (W - cw) / 2, cy = (Hh - ch) / 2, m = float(t - kStartTime), low = live ? G.link.heard.mix[0] : 0, mxx = live ? mouse[0] * mouse[2] : 0, myy = live ? mouse[1] * mouse[2] : 0; Consts c{{float(t), float(W) / Hh, float(W), float(Hh)}}; if (now_.size() != made->layers.size()) Study(); auto& L = now_; auto& b = L[0]; int n0 = 0; mode = nullptr;
        // Fotogramas clave y fórmulas: solo se tocan las propiedades que los llevan
        float loop = made->loop(), at_ = loop > .05f ? std::fmod(std::max(m, 0.f), loop) : m; SYSTEMTIME st; GetLocalTime(&st); auto& he = G.link.heard; Env env{m, loop > .05f ? at_ / loop : 0, live ? he.mix[0] : 0, live ? he.mix[1] : 0, live ? he.mix[2] : 0, live ? he.mix[3] : 0, mxx, myy, 0, 0, float(st.wHour) + st.wMinute / 60.f, float(st.wMinute), float(st.wSecond)};
        bool again = live && m == shownAt; shownAt = m;      // en la segunda pantalla del mismo instante ya está todo movido
        if (!again) for (size_t i = 0; i < L.size(); i++) { auto& o = made->layers[i]; if (o.keys.empty() && plan[i].code.empty()) continue; auto& l = L[i]; auto set = [&](int pr, float f) { float lo, hi; Limits(l, pr, lo, hi); if (auto p = l.At(pr)) *p = std::clamp(f, lo, hi); }; for (auto& [pr, k] : o.keys) set(pr, Along(k, at_)); env.i = float(i); for (auto& [pr, g] : plan[i].code) { auto p = l.At(pr); if (!p) continue; if (!o.keys.count(pr)) *p = *const_cast<Layer&>(o).At(pr); env.v = *p; set(pr, Eval(g, env)); } }
        if (shop && !live && shop->Fresh()) { auto e = env; for (int f = 120; f; f--) { e.t = m - f / 30.f; shop->Act(L, made->layers, e, he.band, false, sample || trial, false); } }      // una foto suelta enseña el guion ya en marcha, no su primer instante
        if (shop && !again) shop->Act(L, made->layers, env, he.band, live, sample || trial, pressed);
        LayerConsts k{}; k.Cv[0] = cx; k.Cv[1] = cy; k.Cv[2] = cw; k.Cv[3] = ch; boxes.assign(L.size(), {});
        auto fill = [&](const Layer& l, float s) { auto v = l.v; Rgb(v[V_C1], k.Tin); Rgb(v[V_C2], k.Tin2); Rgb(v[V_C3], k.E[4]); k.Tin[3] = v[V_ALPHA]; k.Tin2[3] = v[V_BEAT]; k.Q[0] = v[V_STYLE]; k.Q[1] = v[V_FORCE]; k.Q[2] = v[V_SPEED]; k.Q[3] = v[V_SIZE] * s; float a = v[V_TURN] * .0174533f; k.R1[0] = std::cos(a); k.R1[1] = std::sin(a); k.R1[2] = 0; k.R1[3] = v[V_MIX] > .5f || (v[V_BLEND] == 1 && l.kind != LY_BACK) ? 0.f : 1.f; k.N[2] = v[V_DEPTH]; k.Im[0] = v[V_FLIPX] > .5f ? -1.f : 1.f; k.Im[1] = v[V_FLIPY] > .5f ? -1.f : 1.f; k.Im[2] = k.Im[3] = 0;
            const float e[6][4] = {{v[V_COUNT], v[V_SIZE] * s, v[V_EDGE], v[V_SOFT]}, {v[V_SIDES], v[V_ROUND], v[V_SIZE2], v[V_SPIN]}, {v[V_LIFE], v[V_SPREAD], v[V_GRAV], v[V_TURB]}, {v[V_PULL], v[V_AREA], m, a}, {k.E[4][0], k.E[4][1], k.E[4][2], v[V_ALPHA]}, {v[V_W], v[V_H], v[V_TILTX] * .0174533f, v[V_TILTY] * .0174533f}}; memcpy(k.E, e, sizeof e); };
        float own[12]; std::copy(color, color + 12, own); auto plain = [&] { Tint(look, kPlain, color); };
        // El principio de la lista que no cambia nunca se copia ya hecho
        Baked* keep = nullptr; auto screen = rtv; if (fixed_ > 0 && live && !trial) {
            for (auto& q : baked) if (q.key == rtv.p) keep = &q; if (!keep && baked.size() < 6) { baked.push_back({}); keep = &baked.back(); keep->key = rtv; } if (keep) { Com<ID3D11Resource> r; rtv->GetResource(r.put()); Com<ID3D11Texture2D> tx; r->QueryInterface(tx.put()); D3D11_TEXTURE2D_DESC d; tx->GetDesc(&d);
                if (keep->n == fixed_ && keep->tuned == tuned && keep->rt.w == d.Width && keep->rt.h == d.Height) { ID3D11RenderTargetView* no = nullptr; ctx->OMSetRenderTargets(1, &no, nullptr); ctx->CopyResource(tx, keep->rt.t); n0 = fixed_; keep = nullptr; } else if (!Room(keep->rt, d.Width, d.Height)) keep = nullptr; } }
        if (!n0) {
            const Art* wall = b.style() == 3 ? Asset(b.asset) : nullptr; if (b.style() == 7) {} else if (b.style() == 6) { const float dark[4] = {0, 0, 0, 1}; ctx->ClearRenderTargetView(rtv, dark); } else if (!wall && !isVideo && !psBack) { plain(); fill(b, 1); Put(c, k, nullptr, psRamp, false); ctx->Draw(3, 0); }
            else if (wall) {
                plain(); fill(b, 1); double a = wall->w / wall->h, sx = a > 16 / 9. ? 16 / 9. / a : 1, sy = a > 16 / 9. ? 1 : a / (16 / 9.), z = std::max(1.f, b.v[V_SIZE]) * (1 + .06 * b.v[V_DEPTH]) * (1 + .04 * b.v[V_BEAT] * low); sx /= z; sy /= z;
                k.Im[0] = float(sx); k.Im[1] = float(sy); k.Im[2] = float(std::clamp((1 - sx) * b.v[V_X] + .02 * b.v[V_DEPTH] * mxx, 0., 1 - sx)); k.Im[3] = float(std::clamp((1 - sy) * b.v[V_Y] - .02 * b.v[V_DEPTH] * myy, 0., 1 - sy)); int n = 0; k.N[1] = 1;
                for (auto& l : L) if (l.kind == LY_ZONE && l.v[V_SHOW] > .5f && n < 12) { float a2 = l.v[V_TURN] * .0174533f; float z3[3][4] = {{l.v[V_X], l.v[V_Y], l.v[V_W] * .5f / .5625f, l.v[V_H] * .5f}, {std::cos(a2), std::sin(a2), l.v[V_STYLE], l.v[V_FORCE] * 2}, {l.v[V_SPEED], l.v[V_BEAT]}}; if (l.style() == 5) k.N[1] = l.v[V_SPEED]; memcpy(k.Z[n++ * 3], z3, sizeof z3); }
                k.N[0] = float(n); Put(c, k, nullptr, psWall, false, wall->v); ctx->Draw(3, 0);
            } else if (isVideo) DrawImage(t); else DrawScene(t);
        }
        toil = PixelShop::kMost; plain(); bool haveClip = false; auto where = [&](size_t i) { Pose q = Own(L[i], m, low, mxx, myy); for (int u = plan[i].up, n = 0; u >= 0 && n < 16; u = plan[u].up, n++) { auto g = Own(L[u], m, low, mxx, myy); g.s *= L[u].v[V_SIZE]; float dx = (q.x - .5f) * 16 / 9 * g.s, dy = (q.y - .5f) * g.s, co = std::cos(g.a), si = std::sin(g.a); q.x = g.x + (dx * co - dy * si) * 9 / 16; q.y = g.y + dx * si + dy * co; q.s *= g.s; q.a += g.a; q.op *= g.op; q.show &= g.show; } return q; };
        at3.clear(); if (std::any_of(head_.begin(), head_.end(), [](int h) { return h >= 0; })) { at3.resize(L.size()); for (size_t i = 1; i < L.size(); i++) if (head_[i] >= 0) at3[i] = where(i); }
        for (size_t i = 0; i < L.size(); i++) {
            if (keep && int(i) == fixed_) { Com<ID3D11Resource> r; rtv->GetResource(r.put()); ID3D11RenderTargetView* no = nullptr; ctx->OMSetRenderTargets(1, &no, nullptr); ctx->CopyResource(keep->rt.t, r); keep->n = fixed_; keep->tuned = tuned; keep = nullptr; }
            auto& l = L[i]; auto v = l.v; auto& p = plan[i]; if (!i) { if (n0 || b.fx.empty()) continue; }
            if (l.kind == LY_SOLID && head_[i] != int(i)) { haveClip &= !p.source; continue; } Pose q = i && l.kind != LY_SOLID ? where(i) : Pose{};      // las figuras 3D las dibuja su mundo, todas a la vez
            const Art* pic = nullptr; float hw = 0, hh = 0, s = q.s; bool words_ = l.kind == LY_TEXT || l.kind == LY_CLOCK;
            if (l.kind == LY_IMAGE) { if ((pic = Asset(l.asset))) { hw = v[V_W] * cw / 2; hh = hw * pic->h / pic->w; } }
            else if (words_) { if ((l.kind == LY_CLOCK && !live && !sample) || (words.size() >= 32 && !words.count(int(i)))) continue; double ink = 0; for (auto& [n, o] : words) if (n != int(i) && o.v) ink += double(o.w) * o.h; if (ink > 3e7) continue; auto& w = words[int(i)]; auto text = l.kind == LY_CLOCK ? ClockText(l.style(), sample) : Fill(l.text, sample); float z = p.up >= 0 ? L[p.up].v[V_SIZE] : 1; float want = std::clamp(ch * .09f * v[V_SIZE] * z, 6.f, 900.f), px_ = std::floor(want); bool grows = l.keys.count(V_SIZE) || l.code.count(V_SIZE) || p.up >= 0 || (shop && shop->Of(int(i)).touched); if (grows) px_ = std::min(900.f, std::ceil(std::exp2(std::ceil(std::log2(want) * 4 - .001f) / 4))); if (Write(text, l, int(px_), w)) { float fit_ = grows ? want / px_ : 1; pic = &w; hw = w.w / 2 / z * fit_; hh = w.h / 2 / z * fit_; }      // unas letras que crecen se hacen a saltos de tamaño y se ajustan al dibujar: rehacerlas en cada imagen daba tirones
            }
            else if (l.kind == LY_ZONE || l.kind == LY_SHAPE) { hw = v[V_W] * cw / 2; hh = v[V_H] * ch / 2; if (l.kind == LY_ZONE) s = 1; } else if (l.kind == LY_MUSIC) { hh = ch * .16f * v[V_SIZE]; hw = l.style() == 2 ? hh * 1.6f : cw * .29f * v[V_SIZE]; if (l.style() == 2) hh = hw; } else if (l.kind == LY_MODEL) hw = hh = v[V_SIZE] * ch * .31f; else if (l.kind == LY_EMIT) { hw = std::max(.03f, int(v[V_AREA]) >= 2 ? v[V_W] / 2 : 0) * cw; hh = (int(v[V_AREA]) == 5 ? v[V_H] / 2 * ch : int(v[V_AREA]) >= 3 ? hw : .03f * cw); }
            hw *= s; hh *= s; float px = cx + q.x * cw, py = cy + q.y * ch; if (l.kind == LY_MUSIC) boxes[i] = {px / W, (l.style() ? py : py - hh / 2) / Hh, hw / Hh, (l.style() ? hh : hh / 2) / Hh, 1, 0}; else if (hw > 0) boxes[i] = {px / W, py / Hh, hw / Hh, hh / Hh, std::cos(q.a), std::sin(q.a)};
            if (!q.show || l.kind == LY_ZONE || l.kind == LY_GROUP || int(i) < n0) { if (q.show && i && l.kind == LY_GROUP && shop) Shapes(shop->Drawn(int(i)), c, k, q.op); if (p.source) haveClip = false; continue; }
            if (i && (l.kind == LY_GEN || l.kind == LY_EFFECT || l.kind == LY_WORLD || l.kind == LY_SOLID) && --heavy < 0) continue; int fxs = 0; for (auto& x : l.fx) fxs += x.on; int blend = i ? int(v[V_BLEND]) : 0; bool clip_ = v[V_CLIP] > .5f && i > 1; bool slow_ = !i || fxs || v[V_MASK] > .5f || clip_ || p.source || blend > 3 || l.kind == LY_ADJ; if (l.kind == LY_ADJ && !fxs) continue;
            if (!slow_) { mode = blend > 1 ? blends[blend] : nullptr; Content(l, int(i), q, pic, px, py, hw, hh, m, c, k, cw, ch, cx, cy, fill, q.op); mode = nullptr; continue; }
            // Camino largo: la capa se dibuja aparte, pasa por sus efectos y se junta con el resto
            Rt* now = nullptr; float x0 = vx, y0 = vy; if (p.done && p.kept.w == W && p.kept.h == Hh) now = &p.kept;
            else {
                if (!i || l.kind == LY_ADJ) Grab(temp[0]); else { if (!Room(temp[0], W, Hh)) continue; const float zero[4]{}; ctx->ClearRenderTargetView(temp[0].r, zero); rtv = temp[0].r; vx = vy = 0; mode = overAll; Content(l, int(i), q, pic, px, py, hw, hh, m, c, k, cw, ch, cx, cy, fill, 1); mode = nullptr; rtv = screen; vx = x0; vy = y0; }
                int cur = 0; bool whole = !i || l.kind == LY_ADJ || hw <= 0; FilterConsts f{}; f.S[0] = float(W); f.S[1] = float(Hh); f.S[2] = 1.f / W; f.S[3] = 1.f / Hh; f.X[0] = whole ? .5f : px / W; f.X[1] = whole ? .5f : py / Hh; f.X[2] = whole ? .5f : std::max(hw, 1.f) / W; f.X[3] = whole ? .5f : std::max(hh, 1.f) / Hh; std::copy(he.mix, he.mix + 4, f.Y); if (!live) f.Y[0] = f.Y[1] = f.Y[2] = f.Y[3] = 0; f.Z[0] = mouse[0] * .5f + .5f; f.Z[1] = .5f - mouse[1] * .5f; f.Z[2] = live ? mouse[2] : 0; f.Z[3] = ch / 1080; f.P2[1] = m;
                // El último paso del último efecto va directo a la pantalla si después no queda nada que hacerle a la capa: un repaso entero menos.
                bool keeps = p.still && live && !trial && i && l.kind != LY_ADJ && std::count_if(plan.begin(), plan.end(), [](auto& o) { return o.done; }) < 12, direct = v[V_MASK] < .5f && !clip_ && !p.source && !keeps && blend <= 3 && blend != 1 && (l.kind == LY_ADJ ? v[V_ALPHA] * q.op : i ? q.op : 1) > .999f, gone = false; int left = fxs;
                for (auto& x : l.fx) if (x.on) { left--; auto mine = x.own ? Own(x.own) : nullptr; if (mine && (toil -= mine->cost) < 0) continue; auto ps = mine ? mine->ps.p : Coded(psFilter, kFxCode[x.id], x.id); if (!ps) continue; if (mine) { const float g1[4] = {1, 0, .5f, .5f}, g2[4] = {1, 1, 1, 1}; OwnConsts(*x.own, *mine, m, env.p, g1, g2); } int first = cur; std::copy(x.p, x.p + 4, f.P); f.P2[0] = x.p[4]; Rgb(x.color, f.K); for (int g = 0; g < kFx[x.id].passes; g++) { bool half = g + 1 < kFx[x.id].passes && Hh > 500 && (kFx[x.id].passes == 3 || (kFx[x.id].key[0] == 'd' && x.p[0] > .22f)); UINT part = half ? 2 : 1;      // lo difuminado se calcula a media resolución: no se distingue y cuesta la cuarta parte
                    int to = 0; while (to == cur || to == first) to++; auto& dst = half ? small_[cur == 10] : temp[to]; f.P2[2] = float(g); if (direct && !left && g + 1 == kFx[x.id].passes) { Pass(f, ps, rtv, {(cur > 9 ? small_[cur - 10] : temp[cur]).v, temp[first].v}, blends[l.kind == LY_ADJ ? 0 : blend].p, vx, vy); gone = true; break; } if (!Room(dst, (W + part - 1) / part, (Hh + part - 1) / part)) break; Pass(f, ps, dst.r, {(cur > 9 ? small_[cur - 10] : temp[cur]).v, temp[first].v}, nullptr, 0, 0, part); cur = half ? 10 + int(&dst - small_) : to; } }
                if (gone) continue; now = &temp[cur]; if (keeps) { p.kept = std::move(temp[cur]); temp[cur] = {}; p.done = true; now = &p.kept; }
            }
            FilterConsts f{}; f.P[0] = l.kind == LY_ADJ && blend < 4 ? 0.f : float(blend); f.P[1] = l.kind == LY_ADJ ? v[V_ALPHA] * q.op : i ? q.op : 1; f.P[2] = i ? v[V_MASK] : 0; f.P[3] = clip_ && haveClip; f.P2[0] = v[V_MSOFT]; f.P2[1] = v[V_MINV]; f.P2[2] = float(W) / Hh; float ma = v[V_MTURN] * .0174533f; f.K[0] = std::cos(ma); f.K[1] = std::sin(ma); f.X[0] = (cx + v[V_MX] * cw) / W; f.X[1] = (cy + v[V_MY] * ch) / Hh; f.X[2] = v[V_MW] * cw / Hh / 2; f.X[3] = v[V_MH] * ch / Hh / 2;
            if (blend > 3) { if (l.kind == LY_ADJ && now == &temp[0]) {} Grab(back_); } const Art* paint = v[V_MASK] == 1 ? Asset(l.mask) : nullptr; Pass(f, psMix, rtv, {now->v, blend > 3 ? back_.v.p : nullptr, paint ? paint->v.p : nullptr, clipped.v}, blend > 3 ? nullptr : blends[l.kind == LY_ADJ ? 0 : blend].p, vx, vy);
            if (p.source) { haveClip = true; if (Room(clipped, W, Hh)) ctx->CopyResource(clipped.t, now->t); }
        }
        if (keep) { Com<ID3D11Resource> r; rtv->GetResource(r.put()); ID3D11RenderTargetView* no = nullptr; ctx->OMSetRenderTargets(1, &no, nullptr); ctx->CopyResource(keep->rt.t, r); keep->n = fixed_; keep->tuned = tuned; }
        ctx->RSSetState(nullptr); ID3D11ShaderResourceView* none = nullptr; ctx->PSSetShaderResources(0, 1, &none); std::copy(own, own + 12, color);
    }
    template <class F> void Content(const Layer& l, int i, const Pose& q, const Art* pic, float px, float py, float hw, float hh, float m, Consts& c, LayerConsts& k, float cw, float ch, float cx, float cy, F& fill, float op) {
        auto v = l.v; fill(l, q.s); (void)cx; (void)cy; auto tris = [&](UINT n) { ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->Draw(n, 0); }; k.Tin[3] = op; k.E[4][3] = op;
        if (pic || l.kind == LY_SHAPE) {
            k.R0[0] = px; k.R0[1] = py; k.R0[2] = hw; k.R0[3] = hh; k.R1[0] = std::cos(q.a); k.R1[1] = std::sin(q.a); if (l.kind == LY_SHAPE) { Put(c, k, vsQuad, psShape, true); ctx->Draw(4, 0); if (shop) Shapes(shop->Drawn(i), c, k, op); return; }
            k.R1[2] = v[V_ROUND] * std::min(hw, hh); bool text = l.kind != LY_IMAGE; k.Im[2] = text ? 1.f : 0.f; if (text) { k.E[0][2] = v[V_EDGE] * hh * .16f / hw * .5f; k.E[0][3] = v[V_EDGE] * .08f; if (UINT(v[V_C2]) == 1 || UINT(v[V_C2]) == 0xFFFFFF) std::copy(k.Tin, k.Tin + 3, k.Tin2); k.Im[0] = k.Im[1] = 1; }
            if (text && v[V_FORCE] > 0 && k.R1[3] > .5f) { auto d = k; d.R0[0] += ch * .0022f; d.R0[1] += ch * .0030f; for (int e = 0; e < 3; e++) d.Tin[e] = d.Tin2[e] = d.E[4][e] = 0; d.Tin[3] *= v[V_FORCE]; Put(c, d, vsQuad, psQuad, true, pic->v); ctx->Draw(4, 0); }      // una sombra corta: se lee sobre cualquier fondo
            Put(c, k, vsQuad, psQuad, true, pic->v); ctx->Draw(4, 0);
        } else if (l.kind == LY_DUST) { k.R0[2] = v[V_SIZE] * q.s; Put(c, k, vsDust, psDust, true); tris(Ration(UINT(1 + v[V_COUNT] * v[V_COUNT] * 1400), .015f * v[V_SIZE] * q.s * cw) * 6); }
        else if (l.kind == LY_EMIT) { k.R0[0] = q.x; k.R0[1] = q.y; k.E[3][3] = q.a; Put(c, k, vsEmit, psEmit, true); tris(Ration(UINT(1 + v[V_COUNT] * v[V_COUNT] * 3000), .0174f * v[V_SIZE] * q.s * std::max(1.f, v[V_SIZE2]) * cw) * 6); }
        else if (l.kind == LY_MODEL) { UINT g = UINT(8 + v[V_COUNT] * 44); k.R0[0] = q.x; k.R0[1] = q.y; k.R0[2] = float(g); k.E[3][3] = q.a; k.E[0][1] = v[V_SIZE] * q.s; k.Q[3] = v[V_SIZE]; Put(c, k, vsModel, psModel, true); tris(g * g * 12); }
        else if (l.kind == LY_GEN) { k.R0[0] = q.x; k.R0[1] = q.y; k.E[3][3] = q.a; if (int at = GenAt(l.style()); at >= 0) { Put(c, k, nullptr, Coded(psGen, kGenCode[at], at), true); ctx->Draw(3, 0); } else if (auto o = Own(l.own); o && o->ps && (toil -= o->cost) >= 0) { Put(c, k, nullptr, o->ps, true); const float z = 1 / std::max(v[V_SIZE] * q.s, .05f), g1[4] = {std::cos(q.a), std::sin(q.a), (cx + q.x * cw) / W, (cy + q.y * ch) / Hh}, g2[4] = {op, k.R1[3], 0, z * Hh / ch}; float lp = made->loop(); OwnConsts(*l.own, *o, m * v[V_SPEED], lp > .05f ? std::fmod(std::max(m, 0.f), lp) / lp : 0, g1, g2); ctx->Draw(3, 0); } }
        else if (l.kind == LY_WORLD || l.kind == LY_SOLID) World3D(i, m, c, k, ch, op);
        else if (l.kind == LY_EFFECT) { k.R0[0] = q.x; k.R0[1] = q.y; Put(c, k, nullptr, psFx, true); ctx->Draw(3, 0); }
        else if (l.kind == LY_MUSIC) {
            float show = live ? G.link.heard.show : 0; bool fake = (trial || sample) && show <= 0; if (fake) show = 1; if (show <= 0) return; UINT w0 = W, h0 = Hh; float x0 = vx, y0 = vy, z = v[V_SIZE] * q.s; auto d = c; W = UINT(cw * z); Hh = UINT(ch * z); vx += px - W / 2.f; vy += py - Hh / 2.f; d.T[2] = float(W); d.T[3] = float(Hh); std::copy(k.Tin, k.Tin + 3, d.UV); d.O[0] = float(l.style() + 1); d.O[1] = show * op; d.O[2] = Hh * .5f; d.O[3] = .12f + .35f * v[V_FORCE];
            Heard keep = G.link.heard; bool was = live; if (fake) { live = true; for (int e = 0; e < 64; e++) G.link.heard.band[e] = float((.35 + .65 * std::exp(-e * .035)) * (.40 + .45 * std::abs(std::sin(e * .9 + m * 2.1) * std::cos(e * .37 - m * 1.3)))); } auto tone = G.tint; G.tint = 3; Put(d, k, vsMusic, psMusic, true); G.tint = tone; if (fake) { G.link.heard = keep; live = was; }
            tris((l.style() == 2 ? 96 : 64) * 6); W = w0; Hh = h0; vx = x0; vy = y0;
        }
        if (shop) Shapes(shop->Drawn(i), c, k, op);
    }
    bool pressed = false; float shownAt = -1e9f; std::vector<Pose> at3;      // pressed: el botón del ratón, sobre el escritorio
    // Un mundo 3D entero, desde su capa hasta el siguiente mundo. Se dibuja aparte, con suavizado, y se pone en su sitio de una vez.
    void World3D(int head, float m, const Consts& c, LayerConsts k, float ch, float op) {
        auto& L = now_; static const Layer bare = [] { auto w = NewLayer(LY_WORLD); w.v[V_STYLE] = w.v[V_FLOOR] = w.v[V_PITCH] = 0; return w; }(); bool mine = L[head].kind == LY_WORLD; auto& wl = mine ? L[head] : bare; auto w = wl.v; if (!deep) deep = std::make_unique<Deep>(); auto& D = *deep; if (!D.Tools(dev)) return; float fine = CfgInt(L"calidad", 0) == 2 ? 1 : std::min(1.f, 1440.f / std::max(1.f, std::min(float(Hh), ch))); UINT w3 = std::max(16u, UINT(W * fine + .5f)), h3 = std::max(16u, UINT(Hh * fine + .5f)); if (!D.Room(dev, w3, h3, slow || Hh < 500 ? 1024 : 2048, slow)) return;      // el 3D ya va suavizado: a 1440 líneas no se distingue, salvo que se pida la calidad máxima
        struct Item { const Solid3* s; const Art* pic; int edges; std::vector<float> e, bone; CosaC c; bool clear; UINT n; }; long long& left = tris3;      // triángulos por pasada: un fondo ajeno no puede ahogar la gráfica
        std::vector<Body> all; std::vector<Item> it; bool bands = false; for (int i = mine ? head + 1 : head; i < (int)L.size() && (L[i].kind != LY_WORLD); i++) { auto& l = L[i]; if (head_[i] != head || !at3[i].show || at3[i].op <= .003f) continue; auto s = D.Shape(dev, l, i, *made, l.style() == SO_TEXT ? Fill(l.text.empty() ? std::wstring(L"3D") : l.text, sample) : std::wstring()); if (!s) continue; auto& q = at3[i]; Body b; b.layer = i; b.v = l.v; b.x = q.x; b.y = q.y; b.s = q.s; b.a = q.a; b.op = q.op; std::copy(s->half, s->half + 3, b.half); Settle3(b); all.push_back(b); Item o{s, Asset(l.asset), 0, {}, {}, {}, l.v[V_CLEAR] > .004f || q.op < .997f, 0}; if (s->live.alive()) { o.bone.resize(750 * 4); PoseAt(s->live, m * l.v[V_SPEED], o.bone.data()); } if (Is4(l.style())) { o.e.resize(768); o.edges = Edges4(l.style(), m * l.v[V_SPIN] + 3, l.v[V_EDGE] * .06f, o.e.data()); } o.n = UINT(std::min<long long>(Copies(l.v) * std::max(o.edges, 1), left / (s->n / 3 + 1))); if (o.clear && !o.edges) o.n = Ration(o.n, BodySize(b) * ch * std::max({l.v[V_W] * b.half[0], l.v[V_H] * b.half[1], l.v[V_LONG] * b.half[2]})); left -= (long long)o.n * (s->n / 3); if (!o.n) { all.pop_back(); continue; } o.c = Thing3(b, m, o.pic != nullptr, o.edges); it.push_back(std::move(o)); bands |= l.v[V_BANDS] > 0; }
        int fl = int(w[V_FLOOR]); auto cam = Look3(w, m, live ? mouse[0] * mouse[2] : 0, live ? mouse[1] * mouse[2] : 0); auto mc = World3(w, cam, all, m, float(w3), float(h3), ch * fine, float(D.side)); for (auto& b : all) { float q[4]; if (Seen3(b, mc, q)) boxes[b.layer] = {q[0], q[1], q[2] * W / Hh, q[3], 1, 0}; b.near_ = Dot3(cam.F, b.at); } auto env = int(w[V_STYLE]) == 7 ? Asset(wl.asset) : nullptr; if (int(w[V_STYLE]) == 7 && !env) mc.Alto[3] = 1;
        bool fake = bands && (trial || sample) && (!live || G.link.heard.show <= 0), was = live; Heard keep = G.link.heard; if (fake) { live = true; Pretend(m); G.link.heard.mix[0] = .45f; } Begin(c); if (fake) { live = was; G.link.heard = keep; }
        ctx->UpdateSubresource(D.cbW, 0, nullptr, &mc, 0, 0); ID3D11Buffer* cbs[] = {D.cbW, D.cbS, D.cbE}; ctx->VSSetConstantBuffers(3, 3, cbs); ctx->PSSetConstantBuffers(3, 2, cbs); ID3D11SamplerState* sm[] = {smooth, D.cmp, D.wrap}; ctx->PSSetSamplers(0, 3, sm); ctx->RSSetState(D.ras); ctx->OMSetBlendState(D.over, nullptr, ~0u); ID3D11ShaderResourceView* none[6]{}; ctx->PSSetShaderResources(0, 6, none); CosaC last{}; bool sent = false;
        auto draw = [&](size_t i, ID3D11VertexShader* vs, ID3D11PixelShader* ps, bool mirror) { auto& o = it[i]; auto q = o.c; q.Vivo[3] = mirror ? 1.f : 0.f; if (!sent || memcmp(&q, &last, sizeof q)) { BYTE full[sizeof(MundoC)]{}; memcpy(full, &q, sizeof q); ctx->UpdateSubresource(D.cbS, 0, nullptr, full, 0, 0); last = q; sent = true; } if (o.edges) ctx->UpdateSubresource(D.cbE, 0, nullptr, o.e.data(), 0, 0); bool bony = !o.bone.empty(); if (bony) { ctx->UpdateSubresource(D.cbH, 0, nullptr, o.bone.data(), 0, 0); ID3D11Buffer* hb = D.cbH; ctx->VSSetConstantBuffers(6, 1, &hb); vs = vs == Sb.shade.p ? Sb.shadeBone.p : Sb.vsBone.p; } ctx->IASetInputLayout(bony ? Sb.inBone : Sb.in); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); UINT step[2] = {sizeof(Vert), sizeof(Grip)}, zero[2] = {0, 0}; ID3D11Buffer* vb[2] = {o.s->v, o.s->skin}; ctx->IASetVertexBuffers(0, 2, vb, step, zero); ctx->IASetIndexBuffer(o.s->i, DXGI_FORMAT_R32_UINT, 0); ctx->VSSetShader(vs, nullptr, 0); ctx->PSSetShader(ps, nullptr, 0); if (ps) { ID3D11ShaderResourceView* v = o.pic ? o.pic->v.p : nullptr; ctx->PSSetShaderResources(0, 1, &v); } ctx->DrawIndexedInstanced(o.s->n, o.n, 0, 0, 0); };
        // Lo que no ha cambiado no se repite: ni las sombras, ni la imagen entera cuando el mundo está quieto sobre algo que se mueve
        bool calm = !Alive3(wl) && fl != 4, still = true; std::vector<float> key, whole; auto add = [](std::vector<float>& to, const void* p, size_t n) { auto f = (const float*)p; to.insert(to.end(), f, f + n / 4); }; add(key, mc.S, sizeof mc.S); for (size_t i = 0; i < it.size(); i++) { auto& l = L[all[i].layer]; still &= it[i].bone.empty() && l.v[V_BANDS] <= 0 && !(int(l.v[V_REPS]) == 8 || int(l.v[V_REPS]) == 10); add(key, &it[i].c, sizeof(CosaC)); add(key, it[i].e.data(), it[i].e.size() * 4); const UINT who[2] = {it[i].s->serial, it[i].n}; add(key, who, sizeof who); const void* pic = it[i].pic; add(key, &pic, sizeof pic); } whole = key; { auto f = mc; if (calm) f.Ojo[3] = 0; add(whole, &f, sizeof f); const void* e = env; add(whole, &e, sizeof e); } bool same = calm && still && whole.size() == D.wasAll.size() && !memcmp(whole.data(), D.wasAll.data(), whole.size() * 4), dark = still && key.size() == D.wasShade.size() && !memcmp(key.data(), D.wasShade.data(), key.size() * 4); D.wasAll = calm && still ? std::move(whole) : std::vector<float>(); if (!dark) D.wasShade = still ? std::move(key) : std::vector<float>();
        if (!same) { if (mc.Mas[3] > 0 && !dark) { ctx->OMSetRenderTargets(0, nullptr, D.sv); ctx->ClearDepthStencilView(D.sv, D3D11_CLEAR_DEPTH, 1, 0); ctx->OMSetDepthStencilState(D.write, 0); D3D11_VIEWPORT v{0, 0, float(D.side), float(D.side), 0, 1}; ctx->RSSetViewports(1, &v); for (size_t i = 0; i < it.size(); i++) if (it[i].c.Mate[2] < .5f && all[i].op > .5f) draw(i, Sb.shade, nullptr, false); }
        const float zero[4]{}; ID3D11RenderTargetView* rt = D.rt; ctx->OMSetRenderTargets(1, &rt, D.dv); ctx->ClearRenderTargetView(D.rt, zero); ctx->ClearDepthStencilView(D.dv, D3D11_CLEAR_DEPTH, 1, 0); D3D11_VIEWPORT v{0, 0, float(w3), float(h3), 0, 1}; ctx->RSSetViewports(1, &v); ID3D11ShaderResourceView* sv[] = {D.shade, env ? env->v.p : nullptr}; ctx->PSSetShaderResources(4, 2, sv);
        // Primero lo de delante: lo que tapa no se calcula. Y las caras de atrás de una figura cerrada, tampoco
        std::vector<size_t> near_(it.size()); for (size_t i = 0; i < near_.size(); i++) near_[i] = i; std::stable_sort(near_.begin(), near_.end(), [&](size_t a, size_t b) { return all[a].near_ < all[b].near_; }); auto shut = [&](size_t i) { int s = int(all[i].v[V_STYLE]); return !it[i].clear && s < SO_TEXT && s != SO_MOUNTAIN && !Is4(s); };
        for (size_t i = 0; i < it.size(); i++) { auto& o = it[i]; int rep = int(o.c.Rep[0]); if ((rep == 2 || rep == 9 || rep == 10) && o.n == UINT(Copies(all[i].v))) { float a = o.c.Vivo[1], z[3]; for (int e = 0; e < 3; e++) z[e] = o.c.W[e][0] * std::sin(a) + o.c.W[e][2] * std::cos(a); if (Dot3(cam.F, z) < 0) o.c.Rep[0] = -o.c.Rep[0]; } }
        auto flat = [&](ID3D11VertexShader* vs, ID3D11PixelShader* ps, UINT n) { ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); ctx->VSSetShader(vs, nullptr, 0); ctx->PSSetShader(ps, nullptr, 0); ctx->Draw(n, 0); };
        if (mc.Alto[3] > 0) { ctx->OMSetDepthStencilState(D.off, 0); int s = int(mc.Alto[3]); if ((s == 2 || s == 3) && fl != 5 && w3 > 900 && D.Air(dev)) {
            ID3D11RenderTargetView* ar = D.airRt; D3D11_VIEWPORT hv{0, 0, float(D.w / 2), float(D.h / 2), 0, 1}; ctx->OMSetRenderTargets(1, &ar, nullptr); ctx->RSSetViewports(1, &hv); flat(vsWhole, Sb.sky, 3); ctx->OMSetRenderTargets(1, &rt, D.dv); ctx->RSSetViewports(1, &v); ID3D11ShaderResourceView* as = D.airSeen; ctx->PSSetShaderResources(0, 1, &as); flat(vsWhole, Sb.wide, 3); as = nullptr; ctx->PSSetShaderResources(0, 1, &as); } else flat(vsWhole, Sb.sky, 3); } ctx->OMSetDepthStencilState(D.write, 0); if (fl > 1 && fl < 7 && w[V_SHINE] > .01f) { for (auto i : near_) { ctx->RSSetState(shut(i) ? D.backMirror : D.ras); draw(i, Sb.vs, Sb.ps, true); } ctx->RSSetState(D.ras); ctx->ClearDepthStencilView(D.dv, D3D11_CLEAR_DEPTH, 1, 0); } if (fl) flat(Sb.floor, Sb.ground, 4);
        for (auto i : near_) if (!it[i].clear) { ctx->RSSetState(shut(i) ? D.back : D.ras); draw(i, Sb.vs, Sb.ps, false); } ctx->RSSetState(D.ras); std::vector<size_t> far_; for (size_t i = 0; i < it.size(); i++) if (it[i].clear) far_.push_back(i); std::stable_sort(far_.begin(), far_.end(), [&](size_t a, size_t b) { return all[a].near_ > all[b].near_; }); if (!far_.empty()) ctx->OMSetDepthStencilState(D.read, 0); for (auto i : far_) draw(i, Sb.vs, Sb.ps, false);
        ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->PSSetShaderResources(0, 6, none); ctx->OMSetDepthStencilState(nullptr, 0); ctx->IASetInputLayout(nullptr); if (D.samples > 1) ctx->ResolveSubresource(D.flat, 0, D.color, 0, DXGI_FORMAT_B8G8R8A8_UNORM);
        }
        float R0[4] = {W / 2.f, Hh / 2.f, W / 2.f, Hh / 2.f}, R1[4] = {1, 0, 0, 1}, Im[4] = {1, 1, 0, 0}; std::copy(R0, R0 + 4, k.R0); std::copy(R1, R1 + 4, k.R1); std::copy(Im, Im + 4, k.Im); memset(k.E, 0, sizeof k.E); k.Tin[0] = k.Tin[1] = k.Tin[2] = 1; k.Tin[3] = op; Put(c, k, vsQuad, psQuad, true, D.shown); ctx->Draw(4, 0);
    }
    // Los retoques del usuario van en otro dibujante que recoge la imagen de este y le pone lo suyo encima.
    std::unique_ptr<Renderer> top; Com<ID3D11PixelShader> psTouch; Rt entire; float around[4]{0, 0, 0, 1};
    bool Dress(std::shared_ptr<const Creation> c, const std::vector<Surface>& to) {
        if (!c) { top.reset(); around[0] = around[1] = around[2] = 0; return true; } if (!top) { top = std::make_unique<Renderer>(); top->live = live; top->sample = sample; if (!top->Device()) return false; } if (!top->LoadMade(c, to)) return false; if (!top->psTouch) TRY(dev->CreatePixelShader(g_retoque_ps, sizeof g_retoque_ps, nullptr, top->psTouch.put())); if (!isVideo && !isPicture && c->layers.size() > 1) scale = 1; Rgb(c->layers[0].v[V_C1], around); return true;
    }
    // Solo han cambiado los retoques: se aprovecha todo lo demás, así que un vídeo ni se detiene ni vuelve a empezar.
    bool Redress(std::shared_ptr<const Creation> c, const std::vector<Surface>& to) {
        if (!c || !top || !top->made || top->made->layers[0].style() != c->layers[0].style()) { if (Dress(c, to)) return true; top.reset(); return false; }
        if (top->made->layers.size() != c->layers.size()) top->words.clear(); top->made = c; for (auto& l : c->layers) { if (l.kind == LY_GEN) Brew(l); for (auto& x : l.fx) if (x.on) { if (x.own) Own(x.own); else Coded(psFilter, kFxCode[x.id], x.id); } } top->Study(); if (!isVideo && !isPicture && c->layers.size() > 1) scale = 1; Rgb(c->layers[0].v[V_C1], around); return true;
    }
    bool Plain() const { return !isVideo && !isPicture; } bool Loaded() const { return top && top->made && top->made->layers.size() > 1; }
    void DrawTop(double t) {
        auto& o = *top; auto& b = o.now_.empty() ? o.made->layers[0] : o.now_[0]; auto v = b.v; bool moved = v[V_FLIPX] > .5f || v[V_FLIPY] > .5f || v[V_SIZE] != 1 || v[V_TURN] || v[V_X] != .5f || v[V_Y] != .5f; o.W = W; o.Hh = Hh; o.vx = vx; o.vy = vy; o.rtv = rtv; o.tuned = tuned; o.look = {}; std::copy(mouse, mouse + 3, o.mouse); o.sample = sample; o.pressed = pressed;
        if (moved && Room(entire, W, Hh)) { auto to = rtv; float x = vx, y = vy; rtv = entire.r; vx = vy = 0; Bare(t); rtv = to; vx = x; vy = y; FilterConsts f{}; float a = v[V_TURN] * .0174533f; f.P[0] = v[V_X]; f.P[1] = v[V_Y]; f.P[2] = v[V_FLIPX] > .5f ? -1.f : 1.f; f.P[3] = v[V_FLIPY] > .5f ? -1.f : 1.f; f.P2[0] = std::max(v[V_SIZE], .05f); f.P2[1] = std::cos(a); f.P2[2] = std::sin(a); f.P2[3] = v[V_OUT]; f.S[0] = float(W); f.S[1] = float(Hh); std::copy(around, around + 4, f.K); o.Pass(f, o.psTouch, rtv, {entire.v.p}, nullptr, vx, vy); } else Bare(t);
        o.DrawMade(t);
    }
    bool Load(const std::wstring& id, const std::vector<Surface>& to) {
        if (!LoadBare(id, to)) return false; auto c = std::make_shared<Creation>(); if (ReadTouch(id, *c) && Touched(*c)) Dress(c, to); return true;
    }
    bool LoadBare(const std::wstring& id, const std::vector<Surface>& to) {
        if (IsCreation(id)) { look = LookOf(id); auto c = std::make_shared<Creation>(); if (!ReadCreation(CreationPath(id.substr(7)), *c) || !LoadMade(c, to)) return false; Paint(look); return true; }
        auto name = id.substr(id.find(L':') + 1); isVideo = id.rfind(L"video:", 0) == 0; isPicture = IsPicture(id); lively = !CfgIn(L"vida", id).empty(); look = LookOf(id);
        if (!(isVideo ? Video(VideoPath(name)) : isPicture ? Picture(LibraryDir() + name, to, IsAnimated(id) ? 1.05 : 1) : Scene(name))) return false;
        Paint(look); return true;
    }

    // Con dos pantallas de distinto tamaño, cada una guarda sus superficies: compartirlas obligaba a crearlas de nuevo en cada imagen
    struct Kit { Rt temp[3], small_[2], back_, clipped; std::unique_ptr<Deep> deep; std::map<int, Art> words; std::vector<std::pair<bool, Rt>> kept; }; std::map<std::pair<UINT, UINT>, Kit> kits; std::pair<UINT, UINT> kit{0, 0};
    void Swap(Kit& k) { std::swap(temp, k.temp); std::swap(small_, k.small_); std::swap(back_, k.back_); std::swap(clipped, k.clipped); std::swap(deep, k.deep); std::swap(words, k.words); k.kept.resize(plan.size()); for (size_t i = 0; i < plan.size(); i++) { std::swap(plan[i].done, k.kept[i].first); std::swap(plan[i].kept, k.kept[i].second); } }
    void Fitted() { std::pair<UINT, UINT> now{W, Hh}; if (!made || now == kit) return; if (kit.first) Swap(kits[kit]); if (auto it = kits.find(now); it != kits.end()) { Swap(it->second); kits.erase(it); } while (kits.size() > 2) kits.erase(kits.begin()); kit = now; }
    // Hasta cuántas líneas se dibuja. Lo que se calcula punto a punto (generadores, sedas, muchos efectos) no gana nada pasadas 1440; las fotos, las letras y las formas, sí
    double Lines() const { int q = CfgInt(L"calidad", 0); if (q == 1 || !made || slow) return q == 2 && !slow ? 2160. : 1440.; if (q == 2) return 2160; int work = 0; for (auto& l : made->layers) { if (l.v[V_SHOW] < .5f && l.keys.empty() && l.acts.empty()) continue; if (l.kind == LY_GEN || (l.kind == LY_BACK && (l.style() == 2 || l.style() == 4))) return 1440; for (auto& x : l.fx) work += x.on ? kFx[x.id].passes : 0; } return work > 4 ? 1440 : 2160; }
    void Use(const Surface& s) { double z = scale * s.k; rtv = s.rtv; W = std::max(16u, UINT(s.cw * z + .5)); Hh = std::max(16u, UINT(s.ch * z + .5)); vx = float(-s.x * z); vy = float(-s.y * z); fit = s.fit; ground = float((s.y + s.floor) * z); Fitted();
        mouse[0] = float(std::clamp((mx - s.rc.left + s.x) / s.cw * 2 - 1, -1.3, 1.3)); mouse[1] = float(std::clamp(1 - (my - s.rc.top + s.y) / s.ch * 2, -1.3, 1.3)); mouse[2] = float(mz); }
    // Sigue al ratón con suavidad: nunca da saltos, ni siquiera si aparece en la otra punta.
    void Follow(double dt) {
        if ((shop && shop->Clicks()) || (top && top->shop && top->shop->Clicks())) { wchar_t c[32] = L""; if (HWND f = GetAncestor(WindowFromPoint(Cursor()), GA_ROOT)) GetClassNameW(f, c, 32); pressed = GetAsyncKeyState(VK_LBUTTON) < 0 && (!wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW")); }      // solo los clics sobre el escritorio
        POINT p; if (!G.mouse || !GetCursorPos(&p)) { mz *= std::exp(-dt * 4); return; }
        if (mz == 0) { mx = p.x; my = p.y; } double k = 1 - std::exp(-dt * 5); mx += (p.x - mx) * k; my += (p.y - my) * k; mz = std::max(1e-3, mz + (1 - mz) * (1 - std::exp(-dt * 1.2)));
    }
    bool Swapchain(Surface& s) {
        // Las escenas se calculan como mucho a 1440 líneas: por encima no se gana detalle y cuesta el doble.
        if (!isVideo && !isPicture) s.k = std::min(1., Lines() / std::min(s.cw, s.ch)); if (slow) s.k *= .5;
        Com<IDXGIDevice> dd; TRY(dev->QueryInterface(dd.put()));
        Com<IDXGIAdapter> ad; TRY(dd->GetAdapter(ad.put()));
        Com<IDXGIFactory2> f; TRY(ad->GetParent(IID_PPV_ARGS(f.put())));
        DXGI_SWAP_CHAIN_DESC1 d{}; d.Width = std::max(16u, UINT(s.w * scale * s.k + .5)); d.Height = std::max(16u, UINT(s.h * scale * s.k + .5)); d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
        d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = kAhead + 1; d.Scaling = DXGI_SCALING_STRETCH;
        d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        d.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        Com<IDXGISwapChain1> s1; TRY(f->CreateSwapChainForHwnd(dev, s.wnd, &d, nullptr, nullptr, s1.put()));
        TRY(s1->QueryInterface(s.swap.put()));
        f->MakeWindowAssociation(s.wnd, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
        s.swap->SetMaximumFrameLatency(kAhead); s.latency = s.swap->GetFrameLatencyWaitableObject();
        TRY(s.swap->GetBuffer(0, IID_PPV_ARGS(s.target.put())));
        TRY(dev->CreateRenderTargetView(s.target, nullptr, s.rtv.put()));
        return true;
    }
    // La misma ventana para el contenido nuevo: solo cambia de medidas si dibuja a otra resolución.
    bool Adopt(Surface& s) {
        s.k = !isVideo && !isPicture ? std::min(1., Lines() / std::min(s.cw, s.ch)) : 1; if (slow) s.k *= .5; UINT w = std::max(16u, UINT(s.w * scale * s.k + .5)), h = std::max(16u, UINT(s.h * scale * s.k + .5));
        D3D11_TEXTURE2D_DESC d; s.target->GetDesc(&d); if (d.Width == w && d.Height == h) return true;
        s.rtv.reset(); s.target.reset(); ctx->ClearState(); ctx->Flush(); TRY(s.swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT));
        TRY(s.swap->GetBuffer(0, IID_PPV_ARGS(s.target.put()))); TRY(dev->CreateRenderTargetView(s.target, nullptr, s.rtv.put())); return true;
    }
    // Guarda la última imagen de este contenido para poder despedirla con suavidad.
    bool Keep(Surface& s, double t) {
        D3D11_TEXTURE2D_DESC d; s.target->GetDesc(&d); d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; d.MiscFlags = 0; Com<ID3D11Texture2D> x; Com<ID3D11ShaderResourceView> v; auto own = s.rtv;
        TRY(dev->CreateTexture2D(&d, nullptr, x.put())); TRY(dev->CreateShaderResourceView(x, nullptr, v.put())); TRY(dev->CreateRenderTargetView(x, nullptr, s.rtv.put())); Use(s); DrawAll(t); s.rtv = own; rtv.reset(); s.before = v; return true;
    }
    Com<ID3D11VertexShader> vsVeil; Com<ID3D11PixelShader> psVeil; Com<ID3D11SamplerState> soft_;
    bool Veil(const Surface& s, float a) {
        if (!psVeil) { TRY(dev->CreateVertexShader(g_pantalla_vs, sizeof g_pantalla_vs, nullptr, vsVeil.put())); TRY(dev->CreatePixelShader(g_velo_ps, sizeof g_velo_ps, nullptr, psVeil.put())); if (!Over()) return false; std::swap(samp, soft_); bool ok = Linear(); std::swap(samp, soft_); if (!ok) return false; }
        Use(s); D3D11_TEXTURE2D_DESC d; s.target->GetDesc(&d); W = d.Width; Hh = d.Height; vx = vy = 0; Consts c{{0, 1, float(W), float(Hh)}}; c.O[0] = a; Begin(c); ctx->OMSetBlendState(over, nullptr, ~0u); ctx->VSSetShader(vsVeil, nullptr, 0); ctx->PSSetShader(psVeil, nullptr, 0);
        ID3D11ShaderResourceView *v = s.before, *none = nullptr; ID3D11SamplerState* l = soft_; ctx->PSSetShaderResources(0, 1, &v); ctx->PSSetSamplers(0, 1, &l); ctx->Draw(3, 0); ctx->PSSetShaderResources(0, 1, &none); return true;
    }

    bool Offscreen(UINT w, UINT h) {
        W = w; Hh = h;
        D3D11_TEXTURE2D_DESC d{w, h, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET};
        TRY(dev->CreateTexture2D(&d, nullptr, target.put())); TRY(dev->CreateRenderTargetView(target, nullptr, rtv.put()));
        return true;
    }

    void Begin(Consts c) {
        std::copy(color, color + 12, c.C);
        if (live) { auto& h = G.link.heard; std::copy(h.mix, h.mix + 4, c.A); std::copy(h.band, h.band + 64, c.B); std::copy(mouse, mouse + 3, c.M); c.M[3] = float(G.tint); }
        ctx->UpdateSubresource(cb, 0, nullptr, &c, 0, 0);
        ID3D11RenderTargetView* r = rtv; ctx->OMSetRenderTargets(1, &r, nullptr);
        D3D11_VIEWPORT v{vx, vy, float(W), float(Hh), 0, 1}; ctx->RSSetViewports(1, &v);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ID3D11Buffer* b = cb; ctx->VSSetConstantBuffers(0, 1, &b); ctx->PSSetConstantBuffers(0, 1, &b);
        ctx->VSSetShader(vsFull, nullptr, 0); ctx->OMSetBlendState(nullptr, nullptr, ~0u);
    }

    void DrawScene(double time) {
#ifdef PRIVADO
        if (PrivateDraw(time)) return;
#endif
        float t = float(time);
        Consts c{{t, float(W) / Hh, float(W), float(Hh)}};
        Begin(c);
        if (galaxy) { ID3D11ShaderResourceView* v = galaxy; ID3D11SamplerState* l = samp; ctx->PSSetShaderResources(0, 1, &v); ctx->PSSetSamplers(0, 1, &l); }
        ctx->PSSetShader(psBack, nullptr, 0); ctx->Draw(3, 0);
        if (points) {
            ctx->OMSetBlendState(add, nullptr, ~0u);
            ctx->RSSetState(ras); ctx->VSSetShader(vsPts, nullptr, 0); ctx->PSSetShader(psPts, nullptr, 0);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->Draw(points * 3, 0);
        }
    }

    // Descodifica la siguiente imagen. Al llegar al final vuelve al principio.
    bool NextSample(Com<IMFSample>& out) {
        for (int i = 0, rewinds = 0; i < 600; i++) {
            DWORD fl = 0; LONGLONG ts;
            TRY(reader->ReadSample((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nullptr, &fl, &ts, out.put()));
            if (fl & MF_SOURCE_READERF_ERROR) return false;
            if (fl & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) TRY(ReadFormat());
            if (out) { at = ts; seen++; return true; }
            if (fl & MF_SOURCE_READERF_ENDOFSTREAM) {
                if (std::exchange(seen, 0) == 1 && held) { lone = true; out = held; return true; }      // de principio a fin solo hay una imagen: se queda esa y no se vuelve a leer
                if (++rewinds > 2) return false;
                PROPVARIANT p; PropVariantInit(&p); p.vt = VT_I8; p.hVal.QuadPart = 0;
                TRY(reader->SetCurrentPosition(GUID_NULL, p));
            }
        }
        return false;
    }

    // La textura de la gráfica solo admite medidas pares: con una impar, la imagen se pasa a un hueco par repitiendo la última línea o columna, que al dibujar queda fuera.
    // El color va detrás de la última línea, salvo que el tamaño diga que se ha dejado sitio para una más.
    static bool Evened(const BYTE* p, size_t pitch, size_t have, UINT w, UINT h, std::vector<BYTE>& to) {
        size_t W = (w + 1) & ~1u, H = (h + 1) & ~1u, start = pitch * (have == pitch * (H + H / 2) ? H : h), rows = pitch && have > start ? std::min(H / 2, (have - start) / pitch) : 0, wide = std::min(W, pitch & ~size_t(1)); if (!w || !h || pitch < w || !rows || !wide) return false;
        to.resize(W * (H + H / 2)); auto d = to.data(); for (size_t y = 0; y < H; y++, d += W) { memcpy(d, p + pitch * std::min<size_t>(y, h - 1), w); if (W > w) d[w] = d[w - 1]; }
        for (size_t y = 0; y < H / 2; y++, d += W) { memcpy(d, p + start + pitch * std::min(y, rows - 1), wide); if (wide < W) { d[W - 2] = d[wide - 2]; d[W - 1] = d[wide - 1]; } } return true;
    }
    bool Plain(UINT w, UINT h) {      // textura propia donde dejar la imagen
        D3D11_TEXTURE2D_DESC d{}; if (upload) upload->GetDesc(&d);
        if (d.Width != w || d.Height != h) { d = {w, h, 1, 1, DXGI_FORMAT_NV12, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE}; TRY(dev->CreateTexture2D(&d, nullptr, upload.put())); }
        return true;
    }
    bool Fetch(int skip = 1) {
        if (reel) {
            Turn turno; int i = 0; bool ok = true; reel->step = trial ? 1 : stride; reel->aim = (stride * skip - 1) % reel->step; for (int k = 0; k < stride * skip && ok; k++) ok = reel->Next(i);
            if (ok) { at = reel->At(); return Views(reel->avc.tex, UINT(i)); }
            if (FAILED(dev->GetDeviceRemovedReason())) return false;      // la gráfica se ha reiniciado: no es culpa del vídeo
            Log(L"vídeo directo interrumpido (%s): sigue el lector de Windows", reel->avc.why); if (wcscmp(reel->avc.why, L"disco")) CfgPut(L"lector", film.substr(film.find_last_of(L'\\') + 1), L"1"); reel.reset(); srvs.clear(); srvTex = nullptr; if (!Video(film)) return false; }
        if (lone) { at += LONGLONG(stride * skip * 1e7 / fps); return true; }      // el reloj sigue: es el que guía al sonido
        Com<IMFSample> s;
        for (int i = 0; i < stride * skip && !lone; i++) if (!NextSample(s)) return false;
        Turn turno; Com<IMFMediaBuffer> buf; TRY(s->GetBufferByIndex(0, buf.put()));
        Com<IMFDXGIBuffer> dx; Com<ID3D11Texture2D> tex; UINT slice = 0;
        if (SUCCEEDED(buf->QueryInterface(dx.put()))) { TRY(dx->GetResource(IID_PPV_ARGS(tex.put()))); TRY(dx->GetSubresourceIndex(&slice)); soft = false;
            D3D11_TEXTURE2D_DESC d; tex->GetDesc(&d);
            if (!(d.BindFlags & D3D11_BIND_SHADER_RESOURCE)) {      // algunos descodificadores (VP9) no dejan leer su textura: se copia dentro de la gráfica
                if (!Plain(d.Width, d.Height)) return false; ctx->CopySubresourceRegion(upload, 0, 0, 0, 0, tex, slice, nullptr); tex = upload; slice = 0; }
        }
        else {      // esta gráfica no sabe descodificar el formato: lo hace el procesador y aquí solo se sube la imagen
            Com<IMFMediaType> t; UINT w = 0, h = 0; TRY(reader->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, t.put())); MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h); soft = true;
            bool odd = (w | h) & 1; if (!Plain((w + 1) & ~1u, (h + 1) & ~1u)) return false;
            Com<IMF2DBuffer> b2; BYTE* p; LONG pitch; DWORD len; auto lift = [&](size_t step, size_t have) { if (!odd) ctx->UpdateSubresource(upload, 0, nullptr, p, UINT(step), 0); else if (Evened(p, step, have, w, h, even)) ctx->UpdateSubresource(upload, 0, nullptr, even.data(), (w + 1) & ~1u, 0); };
            Com<IMF2DBuffer2> b3; BYTE* from; if (SUCCEEDED(buf->QueryInterface(b3.put())) && SUCCEEDED(b3->Lock2DSize(MF2DBuffer_LockFlags_Read, &p, &pitch, &from, &len))) { if (pitch > 0 && UINT64(p - from) + UINT64(pitch) * h * 3 / 2 <= len) lift(pitch, len - size_t(p - from)); b3->Unlock2D(); }      // sin fiarse de que el descodificador haya dado toda la imagen
            else if (SUCCEEDED(buf->QueryInterface(b2.put())) && SUCCEEDED(b2->Lock2D(&p, &pitch))) { if (pitch > 0) lift(pitch, size_t(pitch) * h * 3 / 2); b2->Unlock2D(); }
            else { TRY(buf->Lock(&p, nullptr, &len)); if (UINT W = (w + 1) & ~1u; len >= W * (h + (h + 1) / 2)) lift(W, len); else if (len >= w * h * 3 / 2) lift(w, len); buf->Unlock(); }
            tex = upload;
        }
        if (!Views(tex, slice)) return false; held = s;    // la gráfica la lee al dibujar
        return true;
    }
    bool Views(ID3D11Texture2D* tex, UINT slice) {
        if (tex != srvTex) {
            D3D11_TEXTURE2D_DESC d; tex->GetDesc(&d);
            srvTex = tex; texW = d.Width; texH = d.Height; srvs.clear(); srvs.resize(d.ArraySize * 2);
        }
        if (slice * 2 + 1 >= srvs.size()) return false;
        if (!srvs[slice * 2]) for (int k = 0; k < 2; k++) {
            D3D11_SHADER_RESOURCE_VIEW_DESC d{}; d.Format = k ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM;
            d.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY; d.Texture2DArray = {0, 1, slice, 1};
            TRY(dev->CreateShaderResourceView(tex, &d, srvs[slice * 2 + k].put()));
        }
        frameSlice = slice; return true;
    }

    void Bind() {
        ID3D11ShaderResourceView* v[2] = {photo}; if (isVideo) { v[0] = srvs[frameSlice * 2]; v[1] = srvs[frameSlice * 2 + 1]; }
        ctx->PSSetShaderResources(0, 2, v); ID3D11SamplerState* sm = samp; ctx->PSSetSamplers(0, 1, &sm);
    }
    // Los lados que la imagen no llena se cubren con ella misma, muy difuminada. Se hace en miniatura: cuesta casi nada.
    bool Backdrop(Consts c, const D3D11_RECT* bars) {
        if (!psBars) {
            TRY(dev->CreatePixelShader(isVideo ? g_video_reducir_ps : g_imagen_reducir_ps, isVideo ? sizeof g_video_reducir_ps : sizeof g_imagen_reducir_ps, nullptr, psSmall.put())); TRY(dev->CreatePixelShader(g_difuso_ps, sizeof g_difuso_ps, nullptr, psBlur.put())); TRY(dev->CreatePixelShader(g_franjas_ps, sizeof g_franjas_ps, nullptr, psBars.put()));
            D3D11_RASTERIZER_DESC rd{D3D11_FILL_SOLID, D3D11_CULL_NONE}; rd.ScissorEnable = TRUE; TRY(dev->CreateRasterizerState(&rd, cut.put()));
            for (int i = 0; i < 2; i++) { D3D11_TEXTURE2D_DESC d{64, 36, 1, 1, DXGI_FORMAT_R11G11B10_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE}; Com<ID3D11Texture2D> t; TRY(dev->CreateTexture2D(&d, nullptr, t.put())); TRY(dev->CreateRenderTargetView(t, nullptr, tinyRt[i].put())); TRY(dev->CreateShaderResourceView(t, nullptr, tiny[i].put())); }
        }
        auto to = rtv; UINT w = W, h = Hh; float x = vx, y = vy; ID3D11ShaderResourceView* none[2]{}; W = 64; Hh = 36; vx = vy = 0;
        c.T[2] = 64; c.T[3] = 36; rtv = tinyRt[0]; Begin(c); Bind(); ctx->PSSetShader(psSmall, nullptr, 0); ctx->Draw(3, 0);
        ctx->PSSetShaderResources(0, 2, none); rtv = tinyRt[1]; Begin(c); ID3D11ShaderResourceView* v = tiny[0]; ctx->PSSetShaderResources(0, 1, &v); ctx->PSSetShader(psBlur, nullptr, 0); ctx->Draw(3, 0);
        ctx->PSSetShaderResources(0, 2, none); rtv = to; W = w; Hh = h; vx = x; vy = y; Begin(c); v = tiny[1]; ctx->PSSetShaderResources(0, 1, &v); ctx->PSSetShader(psBars, nullptr, 0); ctx->RSSetState(cut);
        for (int i = 0; i < 2; i++) { ctx->RSSetScissorRects(1, &bars[i]); ctx->Draw(3, 0); }
        ctx->RSSetState(nullptr); ctx->PSSetShaderResources(0, 2, none); return true;
    }
    void DrawImage(double t) {
        double out = double(W) / Hh, in = double(visW) / visH, fx = 1, fy = 1; UINT w = W, h = Hh; float x = vx, y = vy; bool whole = fit == FIT_WHOLE || (fit == FIT_AUTO && !SameShape(visW, visH, W, Hh));
        Consts c{{float(t), float(out), float(W), float(Hh)}, {float(double(visW) / texW), float(double(visH) / texH), float(double(offX) / texW), float(double(offY) / texH)}, {float((offX + visW - 1.0) / texW), float((offY + visH - 1.0) / texH), float(texW), float(texH)}};
        if (whole) {
            double z = std::min(double(W) / visW, double(Hh) / visH); w = std::min(W, UINT(visW * z + .5)); h = std::min(Hh, UINT(visH * z + .5)); LONG l = LONG(vx), a = LONG(vy); x = vx + (W - w) / 2; y = vy + (Hh - h) / 2; LONG x0 = LONG(x), y0 = LONG(y), r = l + LONG(W), b = a + LONG(Hh);
            if (fit == FIT_WHOLE) { ctx->ClearRenderTargetView(rtv, around); }
            else { D3D11_RECT side[2] = {{l, a, x0, b}, {x0 + LONG(w), a, r, b}}, band[2] = {{l, a, r, y0}, {l, y0 + LONG(h), r, b}}; Backdrop(c, w < W ? side : band); }
        } else if (fit == FIT_STRETCH) {} else if (in > out) fx = out / in; else fy = in / out;
        double at_ = fit == FIT_START ? 0 : fit == FIT_END ? 1 : .5, ax = at_, ay = at_, z = 1;
        if (isPicture && live && lively) {      // una foto con vida: se acerca y se aleja muy despacio, sigue un poco al ratón y late con la música
            double m = t - kStartTime; z = 1 + .022 * (1 - std::cos(m * .06)) + .018 * mz + .010 * G.link.heard.mix[0]; double free = (1 - 1 / z) / 2; ay = std::clamp((1 - fy / z) * at_ + free * (.35 * std::sin(m * .031) - .6 * mouse[1] * mz), 0., 1 - fy / z);
            ax = std::clamp((1 - fx / z) * at_ + free * (.35 * std::sin(m * .043) + .6 * mouse[0] * mz), 0., 1 - fx / z);
        } else { ax *= 1 - fx; ay *= 1 - fy; }
        double cw = visW * fx / z, ch = visH * fy / z; bool same = std::abs(cw - w) < 1.5 && std::abs(ch - h) < 1.5;
        c.T[2] = float(w); c.T[3] = float(h); c.UV[0] = float(cw / texW); c.UV[1] = float(ch / texH); c.UV[2] = float((offX + visW * ax) / texW); c.UV[3] = float((offY + visH * ay) / texH);
        UINT W0 = W, H0 = Hh; float x1 = vx, y1 = vy; W = w; Hh = h; vx = x; vy = y; Begin(c); Bind(); ctx->PSSetShader(same ? psVideo : psVideoUp, nullptr, 0); ctx->Draw(3, 0);
        ID3D11ShaderResourceView* none[2]{}; ctx->PSSetShaderResources(0, 2, none); W = W0; Hh = H0; vx = x1; vy = y1;
    }
    bool Over() { if (over) return true; D3D11_BLEND_DESC b{}; auto& r = b.RenderTarget[0]; r.BlendEnable = TRUE; r.SrcBlend = r.SrcBlendAlpha = D3D11_BLEND_ONE; r.DestBlend = r.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; r.BlendOp = r.BlendOpAlpha = D3D11_BLEND_OP_ADD; r.RenderTargetWriteMask = 7; TRY(dev->CreateBlendState(&b, over.put())); return true; }
    static void Pretend(double m) { for (int e = 0; e < 64; e++) G.link.heard.band[e] = float((.35 + .65 * std::exp(-e * .035)) * (.40 + .45 * std::abs(std::sin(e * .9 + m * 2.1) * std::cos(e * .37 - m * 1.3)))); }
    bool Ears() const { if (top && top->Ears()) return true; if (made) { for (auto& p : plan) if (p.sounds) return true; return !isVideo && !isPicture && made->layers[0].style() == 4; } return !isVideo; }      // ¿hay algo que siga a la música?
    bool Overlay(double t) {      // barras de música, solo mientras suena algo
        if (noBars) return true; float show = live && G.style ? G.link.heard.show : 0; if (show <= 0 && trial && G.demo && G.style) { Heard keep = G.link.heard; Pretend(t); G.link.heard.show = 1; bool ok = Overlay(t); G.link.heard = keep; return ok; } if (show <= 0) return true;      // sin música, al elegir las barras se enseña una muestra
        if (!psMusic) {
            TRY(dev->CreateVertexShader(g_musica_vs, sizeof g_musica_vs, nullptr, vsMusic.put())); TRY(dev->CreatePixelShader(g_musica_ps, sizeof g_musica_ps, nullptr, psMusic.put())); D3D11_RASTERIZER_DESC rd{D3D11_FILL_SOLID, D3D11_CULL_NONE}; TRY(dev->CreateRasterizerState(&rd, ras.put()));
            if (!Over()) return false;
        }
        Consts c{{float(t), float(W) / Hh, float(W), float(Hh)}}; c.O[0] = float(G.style); c.O[1] = show; c.O[2] = (ground > 0 ? ground : float(Hh)) - Hh * .022f; c.O[3] = G.style == 1 ? .20f : .30f; Begin(c);
        ctx->OMSetBlendState(over, nullptr, ~0u); ctx->RSSetState(ras); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(vsMusic, nullptr, 0); ctx->PSSetShader(psMusic, nullptr, 0); ctx->Draw((G.style == 3 ? 96 : 64) * 6, 0); return true;
    }
    void Bare(double t) { if (made) DrawMade(t); else if (isVideo || isPicture) DrawImage(t); else DrawScene(t); }
    void DrawAll(double t) { if (top) DrawTop(t); else Bare(t); Overlay(t); }

    // Dibuja en cada pantalla. Si otra ya tiene exactamente la misma imagen, se copia: cuesta mucho menos que repetirla.
    void Draw(const std::vector<Surface*>& list, double t) {
        for (size_t i = 0; i < list.size(); i++) {
            size_t j = 0; while (j < i && !list[j]->Same(*list[i])) j++;
            if (j < i) { ctx->CopyResource(list[i]->target, list[j]->target); continue; }
            Use(*list[i]); DrawAll(t);
        }
    }
};

// Diagnóstico: con la variable FONDO_TRAZA apunta en registro.txt los milisegundos desde que nació el proceso.
static void Trace(const wchar_t* what) {
    if (!Tracing()) return;
    FILETIME c, e, k, u, n; GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u); GetSystemTimePreciseAsFileTime(&n);
    auto v = [](FILETIME f) { return (ULONGLONG(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    Log(L"%6.1f ms  %s", (v(n) - v(c)) / 1e4, what);
}

// Cambio en caliente: el contenido nuevo se prepara en otro hilo, con la misma gráfica, mientras el actual sigue moviéndose.
struct Relay { std::unique_ptr<Renderer> r; Source to; Source* at; LONG turn; std::shared_ptr<const Creation> only; };      // only: el fondo es el mismo y solo cambian sus retoques
static DWORD WINAPI Prepare(void* p) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); std::unique_ptr<Relay> n((Relay*)p); auto& S = *n->at; auto t0 = GetTickCount64(); n->r = std::make_unique<Renderer>(); auto& r = *n->r; r.isVideo = n->to.id.rfind(L"video:", 0) == 0; r.live = true;
    if (!r.Device()) TerminateProcess(GetCurrentProcess(), 3); r.Shield(); r.tuned = G.tuned; if (!r.Load(n->to.id, n->to.out) || (r.isVideo && !(r.primed = r.Fetch()))) TerminateProcess(GetCurrentProcess(), 3);      // el vigilante abre otro desde cero
    if (Tracing()) Log(L"relevo preparado en %d ms: %s", int(GetTickCount64() - t0), n->to.id.c_str()); if (n->turn != S.turn) return 0;      // ya se ha elegido otro
    delete (Relay*)InterlockedExchangePointer(&S.next, n.release()); SetEvent(S.ready); return 0;
}

// Diagnóstico: con FONDO_PERFIL cuenta en qué se van los ciclos del procesador, por fases y en total.
struct Meter {
    bool on = GetEnvironmentVariableW(L"FONDO_PERFIL", nullptr, 0) > 0; ULONG64 sum[6]{}, last = 0, start = 0, proc = 0; int n = 0; ULONGLONG t0 = 0;
    void Go() { if (on) QueryThreadCycleTime(GetCurrentThread(), &last); }
    void Hit(int k) { if (!on) return; ULONG64 c; QueryThreadCycleTime(GetCurrentThread(), &c); sum[k] += c - last; last = c; }
    void End() {
        if (!on) return; if (++n == 60) { QueryProcessCycleTime(GetCurrentProcess(), &proc); std::fill(sum, sum + 6, 0); t0 = GetTickCount64(); } if (n != 360) return;
        ULONG64 p; QueryProcessCycleTime(GetCurrentProcess(), &p); double f = 300 * 1000.; Log(L"perfil, miles de ciclos por imagen: espera %.0f, leer %.0f, dibujar %.0f, freno %.0f, enviar %.0f; hilo %.0f, proceso %.0f", sum[0] / f, sum[1] / f, sum[2] / f, sum[3] / f, sum[4] / f, (sum[0] + sum[1] + sum[2] + sum[3] + sum[4]) / f, (p - proc) / f);
    }
};
static bool RenderLoop(Source& S) {
    Meter perf; auto hear = [&](Renderer& r) { S.ears = r.Ears(); bool any = G.style > 0; for (auto& s : G.src) any |= s.ears; WantSound(any); };
    auto own = std::make_unique<Renderer>(); own->isVideo = S.id.rfind(L"video:", 0) == 0; own->live = true;
    {
        Turn t; auto& r = *own;
        if (!r.Device()) return false;
        Trace(L"dispositivo");
        if (!r.Load(S.id, S.out)) return false; r.tuned = G.tuned; if (&S == G.voice) G.link.length = r.length;
        Trace(L"contenido");
        for (auto& s : S.out) if (!r.Swapchain(s)) return false;
        Trace(L"superficie"); hear(r);
    }
    bool first0 = &S == &G.src[0] && !G.saver; double fps = 30; LONG thrift = 0; auto pace = [&] {
        auto& r = *own; int limit = 10; for (auto& s : S.out) limit = std::max(limit, s.fps); if (r.slow) limit = std::min(limit, 24); thrift = G.thrift; if (thrift) limit = std::min(limit, 15); fps = limit;      // con batería, si se ha pedido, a media marcha
       
        if (r.isVideo) { r.stride = std::max(1, (int)std::lround(r.fps * S.speed / limit)); fps = r.fps * S.speed / r.stride; }
        for (auto& s : S.out) s.every = std::max(1, int(fps / s.fps + .05));      // una pantalla más tranquila dibuja una de cada dos, sin perder la sincronía
    }; pace(); if (own->made && own->isVideo && !G.saver && (first0 || !G.voice)) { G.voice = &S; G.link.speed = S.speed; G.link.length = own->length; SetSong(SoundPath(own->clip)); }

    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);      // Windows 10 antiguo
    LARGE_INTEGER f, now; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&now);
    double freq = double(f.QuadPart), base = 1 / fps, period = base, due = now.QuadPart / freq, t = kStartTime, last = 0, ratio = 1, veil = 0;
    bool shown = false, resumed = false, byVsync = false, once = false, first = &S == &G.src[0]; UINT64 count = 0; LONG mine = 0; int ahead = 1, place = 0;
    Surface* lead = nullptr; Com<IDXGIFactory1> cards; int step = 1; std::vector<Surface*> list;

    auto change = [&](std::unique_ptr<Relay> n) {
        Turn turno; bool seen = shown && (G.hidden & S.mask) != S.mask && !own->slow; for (auto& s : S.out) { s.before.reset(); if (seen) own->Keep(s, t); }
        own = std::move(n->r); S.landed = n->turn; S.id = n->to.id; S.speed = n->to.speed; for (size_t i = 0; i < S.out.size(); i++) { auto &a = S.out[i], &b = n->to.out[i]; a.fps = b.fps; a.fit = b.fit; a.floor = b.floor; a.cw = b.cw; a.ch = b.ch; a.x = b.x; a.y = b.y; if (!own->Adopt(a)) return false; }
        if (bool v = own->isVideo && !G.saver; v ? first || !G.voice || G.voice == &S : G.voice == &S) {
            Source* o = v ? &S : nullptr; if (!v && !G.saver) for (auto& k : G.src) if (&k != &S && k.id.rfind(L"video:", 0) == 0) { o = &k; break; }      // este ya no es un vídeo: suena el de la siguiente pantalla que tenga uno
            if (o) G.link.speed = o->speed; G.link.length = v ? own->length : 0; if (v) G.link.at = own->at; G.link.shown = shown; G.voice = o; G.link.covered = o && (G.hidden & o->mask) == o->mask; SetSong(!o ? L"" : SoundPath(v && own->made ? own->clip : o->id.substr(6))); }
        pace(); hear(*own); base = period = 1 / fps; lead = nullptr; t = kStartTime; mine = 0; veil = seen ? .35 : 0; once = true; if (!seen) return true; QueryPerformanceCounter(&now); due = now.QuadPart / freq; last = 0; return true;
    };
    for (;;) {
        if (S.next) if (std::unique_ptr<Relay> n((Relay*)InterlockedExchangePointer(&S.next, nullptr)); n && !change(std::move(n))) return false;
        if (S.dress) if (std::unique_ptr<Relay> n((Relay*)InterlockedExchangePointer(&S.dress, nullptr)); n && n->turn == S.turn) {
            bool has = n->only && n->only->layers.size() > 1, done; { Turn turno; done = !(own->Plain() && has != own->Loaded()) && own->Redress(n->only, S.out); } if (done) { once = true; hear(*own); } else { n->turn = InterlockedIncrement(&S.turn); CloseHandle(CreateThread(nullptr, 0, Prepare, n.release(), 0, nullptr)); }      // en una escena, llevar o no cosas encima cambia su tamaño: se prepara entera
        }
        auto& r = *own; LONG hidden = shown && !once ? G.hidden : 0;
        if ((hidden & S.mask) == S.mask) {
            // Todo queda preparado pero inmóvil: ni procesador ni gráfica. No se fuerza a soltar memoria,
            // porque el controlador de NVIDIA se despertaría a recuperarla.
            HANDLE w2[] = {G.quit, S.wake, S.ready}; veil = 0; for (auto& s : S.out) s.before.reset();
            if (WaitForMultipleObjects(3, w2, FALSE, INFINITE) == WAIT_OBJECT_0) return true;      // un cambio estando tapado se dibuja ya: al volver no asoma el anterior
            QueryPerformanceCounter(&now); due = now.QuadPart / freq; last = 0; resumed = true; continue;
        }
        // Nada se mueve ahora mismo (una foto con textos, un reloj): se duerme hasta que algo cambie de verdad.
        if (shown && !once && veil <= 0 && !place && mine > 2 && r.tuned == G.tuned) if (bool watch = false; double calm_ = r.Calm(&watch)) if (calm_ > .1) {
            HANDLE w4[] = {G.quit, S.ready}; double end = GetTickCount64() / 1000. + calm_; for (;;) { double left = end - GetTickCount64() / 1000.; if (left <= 0 || G.hidden != hidden || r.tuned != G.tuned || r.Calm(&watch) <= .05) break; DWORD k = WaitForMultipleObjects(2, w4, FALSE, DWORD(std::min(left, watch ? .06 : 1.) * 1000) + 1); if (k == WAIT_OBJECT_0) return true; if (k == WAIT_OBJECT_0 + 1) break; }
            QueryPerformanceCounter(&now); due = now.QuadPart / freq; last = 0; if (S.next || S.dress || (G.hidden & S.mask) == S.mask) continue;
        }
        // Solo se dibujan las pantallas que se ven. La primera marca el paso de las demás.
        int calm = 99; for (auto& s : S.out) if (!(hidden >> s.mon & 1)) calm = std::min(calm, s.every);
        list.clear(); for (auto& s : S.out) if (!(hidden >> s.mon & 1) && s.every == calm) list.push_back(&s);
        for (auto& s : S.out) if (!(hidden >> s.mon & 1) && s.every > calm && mine % (s.every / calm) == 0) list.push_back(&s);
        if (list[0] != lead || step != calm) {
            // Ritmo marcado por la pantalla: cada imagen dura un número entero de refrescos (24 fps en 60 Hz: 2, 3, 2, 3...).
            lead = list[0]; step = calm; period = base * step; count = 0; ratio = lead->hz * period; if (std::abs(ratio - std::round(ratio)) < .05) ratio = std::round(ratio);
            byVsync = ratio >= 1 && ratio <= 4 && (!r.isVideo || ratio == std::round(ratio));
        }
        if ((r.slow || !r.decodes) && mine % 100 == 99) { if (!cards) CreateDXGIFactory1(IID_PPV_ARGS(cards.put())); else if (!cards->IsCurrent()) TerminateProcess(GetCurrentProcess(), EXIT_CARD); }      // dibujaba el procesador y ha aparecido otra gráfica (un controlador recién instalado): se empieza de nuevo con ella
        HANDLE waits[] = {G.quit, lead->latency}; perf.Go();
        // Por tandas: se duerme hasta que la última imagen en cola sale a pantalla y entonces se preparan varias seguidas.
        if (!place) { static int most = std::clamp(CfgInt(L"tanda", kAhead), 1, kAhead); ahead = shown && !resumed && !once && veil <= 0 && byVsync && list.size() == 1 && S.out.size() == 1 && G.src.size() == 1 && !r.Chasing() ? G.link.heard.show > 0 || G.link.heard.mix[3] > 0 ? std::min(most, 2) : most : 1; }
        if (ahead > 1 && !place) {
            QueryPerformanceCounter(&now); double n = now.QuadPart / freq, target = due - period * .45; if (target > n) { LARGE_INTEGER d; d.QuadPart = -LONGLONG((target - n) * 1e7); SetWaitableTimer(timer, &d, 0, nullptr, nullptr, FALSE); HANDLE w3[] = {G.quit, timer}; if (WaitForMultipleObjects(2, w3, FALSE, 1000) == WAIT_OBJECT_0) return true; }
            for (int k = 0; k < ahead - 1; k++) if (WaitForMultipleObjects(2, waits, FALSE, 1000) == WAIT_OBJECT_0) return true;      // todas las anteriores han salido ya
            QueryPerformanceCounter(&now); double late = now.QuadPart / freq - std::max(n, target); due = late > .0004 ? now.QuadPart / freq + period * .45 : due - period * .004;      // se engancha al ritmo real de la pantalla
        }
        if ((ahead == 1 || !place) && WaitForMultipleObjects(2, waits, FALSE, 1000) == WAIT_OBJECT_0) return true;
        perf.Hit(0);
        // Si otra pantalla aún no ha enseñado su imagen anterior, se salta esta: nunca frena a las demás.
        for (size_t i = list.size(); i-- > 1;) if (WaitForSingleObject(list[i]->latency, 0) != WAIT_OBJECT_0) list.erase(list.begin() + i);
        int more = &S == G.voice && G.link.nudge ? (int)InterlockedExchange(&G.link.nudge, 0) : 0; if (r.isVideo && !std::exchange(r.primed, false) && more >= 0 && !r.Fetch(step + more)) return false; if (&S == G.voice) { G.link.frame = step * base * S.speed; LARGE_INTEGER q; QueryPerformanceCounter(&q); G.link.when = q.QuadPart + LONGLONG((place + 1) * period * freq); G.link.at = r.at; } perf.Hit(1);
        if (r.tuned != G.tuned) { r.tuned = G.tuned; r.Paint(LookOf(S.id)); hear(r); if (thrift != G.thrift) { pace(); base = 1 / fps; period = base * step; count = 0; ratio = lead->hz * period; if (std::abs(ratio - std::round(ratio)) < .05) ratio = std::round(ratio); byVsync = ratio >= 1 && ratio <= 4 && (!r.isVideo || ratio == std::round(ratio)); } }
        if ((!r.isVideo || r.made) && shown) r.Follow(period);
        { Turn turno; r.Draw(list, t); once = false;
            if (veil > 0) { veil -= period; for (auto s : list) if (s->before) { if (veil > 0) r.Veil(*s, float(veil / .35)); else s->before.reset(); } } }
        perf.Hit(2);
        // Si la gráfica no sabe descodificarlo se ve igual, pero gasta procesador: se convierte una vez en segundo plano.
        if (auto name = r.isVideo && r.soft && !r.slow && !mine ? r.made ? r.clip : S.id.substr(6) : L""; !name.empty() && VideoPath(name).find(L".ligero.") == std::wstring::npos && CfgIn(L"intentados", name).empty()) { CfgPut(L"pendiente", name, L"1"); PostMessageW(G.host, WMA_HEAVY, 0, 0); }
        // Tras un arranque la escena toma velocidad poco a poco: se pasa de quieto a movimiento sin tirón.
        double ease = std::min(1.0, mine * period / 1.2);
        double step = byVsync && !r.isVideo && lead->hz > 1 ? (std::llround((count + 2) * ratio) - std::llround((count + 1) * ratio)) / lead->hz : period; t += step * S.speed * ease * ease * (3 - 2 * ease);      // si una imagen va a durar más refrescos que otra, lo que se mueve avanza lo mismo: así no da tirones

        // Freno: con ritmo por reloj, o si la pantalla dejara de marcar el paso, nunca se dibuja de más.
        QueryPerformanceCounter(&now); double n = now.QuadPart / freq;
        double target = byVsync ? std::max(last + period * .6, due - period * .4) : due;
        if (ahead == 1 && target > n) {
            LARGE_INTEGER d; d.QuadPart = -LONGLONG((target - n) * 1e7);
            SetWaitableTimer(timer, &d, 0, nullptr, nullptr, FALSE);
            HANDLE w3[] = {G.quit, timer};
            if (WaitForMultipleObjects(2, w3, FALSE, 1000) == WAIT_OBJECT_0) return true;
        }
        perf.Hit(3);
        {
            Turn turno;
            for (auto s : list) {
                HRESULT hr = s->swap->Present(byVsync && s == lead ? UINT(std::llround((count + 1) * ratio) - std::llround(count * ratio)) : 1, 0);
                if (FAILED(hr)) { Log(L"Presentar 0x%08lX, motivo 0x%08lX", hr, r.dev->GetDeviceRemovedReason()); return false; }
            }
        }
        perf.Hit(4); perf.End();
        count++; mine++; QueryPerformanceCounter(&now);
        if (first && !resumed && last > 0 && now.QuadPart / freq - last > period * (ahead + .4)) InterlockedIncrement(&G.late);
        last = now.QuadPart / freq;
        if (resumed) { resumed = false; if (first) G.resumeUs = LONG((last - G.wokeAt / freq) * 1e6); }
        due += period; if (due < last - period) due = last; if (++place >= ahead) place = 0;
        if (first) InterlockedIncrement(&G.frames);
        if (!shown) {     // la ventana aparece con la primera imagen lista: sin parpadeo negro
            shown = true; Trace(L"primera imagen"); if (&S == G.voice) { G.link.shown = 1; PokeSound(); } for (auto& s : S.out) { ShowWindowAsync(s.wnd, SW_SHOWNA); PostMessageW(s.wnd, WM_APP + 60, 0, 0); }
            if (!InterlockedDecrement(&G.pending)) PostMessageW(G.host, WMA_READY, (WPARAM)G.src[0].out[0].wnd, 0);
            // Pantallas sin sincronizar: esta arranca un poco después, desde la misma imagen fija y sin ningún salto.
            if (S.hold > 0) { if (WaitForSingleObject(G.quit, DWORD(S.hold * 1000)) == WAIT_OBJECT_0) return true; QueryPerformanceCounter(&now); due = last = now.QuadPart / freq; }
        }
    }
}

static DWORD WINAPI RenderThread(void* p) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    // Trabaja medio milisegundo por imagen: pasa delante para no dar tirones cuando el PC está cargado.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    THREAD_POWER_THROTTLING_STATE q{THREAD_POWER_THROTTLING_CURRENT_VERSION, THREAD_POWER_THROTTLING_EXECUTION_SPEED, 0};
    SetThreadInformation(GetCurrentThread(), ThreadPowerThrottling, &q, sizeof q);
    if (!RenderLoop(*(Source*)p)) TerminateProcess(GetCurrentProcess(), 3);
    TerminateProcess(GetCurrentProcess(), 0);   // Windows libera todo de golpe
    return 0;
}

static bool Swap(); static void Floors(); static std::map<HWND, int> Checks;      // cuántas veces se ha mirado ya que nada tape el fondo
static LRESULT CALLBACK PlayerProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (G.saver) switch (m) {      // cualquier gesto cierra el salvapantallas
        case WM_MOUSEMOVE: { POINT p; GetCursorPos(&p); if (GetTickCount64() - G.born < 700) { G.rest = p; return 0; } if (std::abs(p.x - G.rest.x) + std::abs(p.y - G.rest.y) < 12) return 0; TerminateProcess(GetCurrentProcess(), 0); return 0; }
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_MOUSEWHEEL: TerminateProcess(GetCurrentProcess(), 0); return 0;
        case WM_ACTIVATEAPP: if (!wp && GetTickCount64() - G.born > 1500) TerminateProcess(GetCurrentProcess(), 0); return 0;
        case WM_SETCURSOR: SetCursor(nullptr); return TRUE;
        case WM_SYSCOMMAND: if ((wp & 0xFFF0) == SC_SCREENSAVE) return 0; break;
        case WM_NCHITTEST: return HTCLIENT;
    }
    switch (m) {
    case WM_APP + 60:      // primera imagen lista: aparece fundiéndose con lo que había y, un poco después, se suelta la memoria del arranque
        if (G.raised) { SetTimer(w, 1, 15, nullptr); SetCoalescableTimer(w, 3, 1500, nullptr, 500); } if (w == G.src[0].out[0].wnd) { SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); SetCoalescableTimer(w, 2, 2500, nullptr, 500); } return 0;
    case WM_TIMER:
        if (wp == 1) { int a = std::min(255, (int)(LONG_PTR)GetPropW(w, L"velo") + 14); SetPropW(w, L"velo", (HANDLE)(LONG_PTR)a); SetLayeredWindowAttributes(w, 0, BYTE(a), LWA_ALPHA); if (a == 255) KillTimer(w, 1); }
        else if (wp == 3) {      // recién encendido, el Explorador termina de montar el escritorio después: se comprueba que nada ha quedado por encima
            if (++Checks[w] >= 4) KillTimer(w, 3); else SetCoalescableTimer(w, 3, 5000u * Checks[w], nullptr, 1000);
            HWND p = GetParent(w), view = FindWindowExW(p, nullptr, L"SHELLDLL_DefView", nullptr), back = FindWindowExW(p, nullptr, L"WorkerW", nullptr); bool under = false, over = false; for (HWND h = w; (h = GetWindow(h, GW_HWNDPREV)) != nullptr;) { under |= h == back; over |= h == view; }
            if (view && !over) SetWindowPos(w, view, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); if (back && under) SetWindowPos(back, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        } else { KillTimer(w, 2); HEAP_OPTIMIZE_RESOURCES_INFORMATION o{HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION}; HeapSetInformation(nullptr, HeapOptimizeResources, &o, sizeof o); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
        return 0;
    case WMA_TUNE: if (wp) HushSound(wp == 1); if (lp) Floors(); ReadFx(); TuneSound(); return 0;      // lp: ha cambiado el sitio de la barra de tareas
    case WMA_SWAP: return Swap();
    case WMA_PAUSE: {
        LARGE_INTEGER q; QueryPerformanceCounter(&q); G.wokeAt = q.QuadPart; InterlockedExchange(&G.hidden, (LONG)wp); LONG all = 0; for (auto& s : G.src) all |= s.mask; if (((LONG)wp & all) == all) ResetEvent(G.link.seen); else SetEvent(G.link.seen);
        for (auto& s : G.src) if (((LONG)wp & s.mask) == s.mask) ResetEvent(s.wake); else SetEvent(s.wake); G.link.covered = G.voice && ((LONG)wp & G.voice->mask) == G.voice->mask;
        PokeSound();
        return 0; }
    case WMA_FRAMES: return wp == 1 ? G.resumeUs : wp == 2 ? G.late : wp == 3 ? SoundState() : G.frames;
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_ERASEBKGND: return 1;
    case WM_CLOSE: ShowWindow(w, SW_HIDE); TerminateProcess(GetCurrentProcess(), 0); return 0;   // sin nada que guardar: cierre inmediato
    case WM_DESTROY: SetEvent(G.quit); PostQuitMessage(0); return 0;   // el Explorador se ha cerrado
    }
    return DefWindowProcW(w, m, wp, lp);
}

// Reparto: qué contenido va a qué pantallas. Pantallas con el mismo fondo comparten contenido.
static std::vector<Source> Plan(const std::vector<Monitor>& mons) {
    std::vector<Source> src; int lay = mons.size() > 1 ? Layout() : LAY_SAME; bool sync = CfgInt(L"sincro", 1) != 0 || lay == LAY_SPAN; RECT all = Bounds(mons);
    std::vector<int> order; for (int pass = 1; pass >= 0; pass--) for (int i = 0; i < (int)mons.size(); i++) if (mons[i].primary == (pass == 1)) order.push_back(i);     // la principal marca el paso
    for (int i : order) {
        auto& m = mons[i]; auto id = WallpaperFor(m); auto opt = OptionsOf(m); if (G.saver && !IsAnimated(id)) id = L"escena:cosmos"; else if (!G.saver && (!NeedsPlayer(id) || opt.still)) continue;
        double speed = (lay == LAY_SPAN ? OptionsOf(mons[order[0]]) : opt).speed / 100., delay = sync ? 0 : opt.delay;
        Source* s = nullptr; for (auto& o : src) if (o.id == id && o.speed == speed && o.hold == delay) s = &o;
        if (!s) { src.emplace_back(); s = &src.back(); s->id = id; s->hold = delay; s->speed = speed; s->stamp = Stamp(id); s->touch = Mark(id); }
        Surface o; o.mon = i; o.fps = opt.fps; o.fit = lay == LAY_SPAN ? FIT_FILL : opt.fit; o.rc = m.rc; o.floor = m.work.bottom - m.rc.top; o.hz = m.hz; o.w = m.rc.right - m.rc.left; o.h = m.rc.bottom - m.rc.top; o.cw = o.w; o.ch = o.h;
        if (lay == LAY_SPAN) { o.cw = all.right - all.left; o.ch = all.bottom - all.top; o.x = m.rc.left - all.left; o.y = m.rc.top - all.top; }
        s->out.push_back(std::move(o)); s->mask |= 1 << i;
    }
    return src;
}
// Dónde se apoyan las barras de música. Se cambia sobre la marcha: preparar otra vez el fondo solo por esto sería volver a empezarlo.
static void Floors() {
    auto plan = Plan(Monitors()); if (G.saver || plan.size() != G.plan.size()) return; for (size_t i = 0; i < plan.size(); i++) if (plan[i].mask != G.plan[i].mask) return;
    Turn turno; for (size_t i = 0; i < plan.size(); i++) for (size_t k = 0; k < plan[i].out.size(); k++) G.src[i].out[k].floor = G.plan[i].out[k].floor = plan[i].out[k].floor;
}
static bool Swap() {      // solo si las pantallas y su reparto siguen igual; si no, el vigilante abre otro reproductor
    auto plan = Plan(Monitors()); if (G.saver || G.pending > 0 || plan.size() != G.plan.size()) return false;
    for (size_t i = 0; i < plan.size(); i++) { auto &a = plan[i], &b = G.plan[i]; if (a.mask != b.mask || a.hold != b.hold) return false; for (size_t k = 0; k < a.out.size(); k++) if (!EqualRect(&a.out[k].rc, &b.out[k].rc) || a.out[k].hz != b.out[k].hz) return false; }
    for (size_t i = 0; i < plan.size(); i++) {
        auto &a = plan[i], &b = G.plan[i]; bool same = a.id == b.id && a.stamp == b.stamp && a.speed == b.speed; for (size_t k = 0; k < a.out.size(); k++) same &= a.out[k].Same(b.out[k]) && a.out[k].fps == b.out[k].fps; bool differs = !same; if (same && a.touch == b.touch) continue;
        bool hot = !differs && G.src[i].landed == G.src[i].turn; auto n = new Relay{nullptr, a, &G.src[i], hot ? G.src[i].turn : InterlockedIncrement(&G.src[i].turn)}; if (hot) { auto c = std::make_shared<Creation>(); if (ReadTouch(a.id, *c) && Touched(*c)) n->only = c; delete (Relay*)InterlockedExchangePointer(&G.src[i].dress, n); SetEvent(G.src[i].ready); continue; } CloseHandle(CreateThread(nullptr, 0, Prepare, n, 0, nullptr));
    }
    if (G.raised) for (auto& s : G.src) for (auto& o : s.out) { Checks[o.wnd] = 2; SetCoalescableTimer(o.wnd, 3, 4000, nullptr, 1000); }
    G.plan = std::move(plan); SetCoalescableTimer(G.src[0].out[0].wnd, 2, 6000, nullptr, 2000); return true;
}

int RunSaver(HINSTANCE hi) { G.saver = true; G.born = GetTickCount64(); GetCursorPos(&G.rest); return RunPlayer(hi, nullptr); }
// ¿Lo abrirá el lector propio? Entonces ni se despiertan los medios de Windows.
static bool OwnReader(const std::wstring& id) { auto p = VideoPath(id.substr(6)); auto d = p.find_last_of(L'.'); return d != p.npos && (!_wcsicmp(p.c_str() + d, L".mp4") || !_wcsicmp(p.c_str() + d, L".mov") || !_wcsicmp(p.c_str() + d, L".m4v")) && CfgInt(L"directo", 1) && CfgIn(L"lector", p.substr(p.find_last_of(L'\\') + 1)).empty(); }
int RunPlayer(HINSTANCE hi, HWND host) {
    G.host = host; G.quit = CreateEventW(nullptr, TRUE, FALSE, nullptr); G.link.quit = G.quit; G.link.seen = CreateEventW(nullptr, TRUE, TRUE, nullptr); ReadFx();
    Trace(L"inicio");
    auto mons = Monitors(); G.src = Plan(mons); G.plan = G.src; for (auto& s : G.src) { s.wake = CreateEventW(nullptr, TRUE, TRUE, nullptr); s.ready = CreateEventW(nullptr, FALSE, FALSE, nullptr); }
    if (G.src.empty()) return 0;
    G.multi = G.src.size() > 1; G.pending = (LONG)G.src.size();
    for (auto& s : G.src) if (!G.media && s.id.rfind(L"video:", 0) == 0 && !OwnReader(s.id))      // se prepara a la vez que la gráfica
        G.media = CreateThread(nullptr, 0, [](void*) -> DWORD { CoInitializeEx(nullptr, COINIT_MULTITHREADED); return MFStartup(MF_VERSION, MFSTARTUP_LITE); }, nullptr, 0, nullptr);
    // Suena el vídeo de la pantalla principal o, si ahí no hay ninguno, el de la siguiente; en el salvapantallas no suena nada.
    if (!G.saver) { G.link.speed = G.src[0].speed; for (auto& s : G.src) if (s.id.rfind(L"video:", 0) == 0) { G.voice = &s; G.link.speed = s.speed; G.link.file = SoundPath(s.id.substr(6)); break; } StartSound(&G.link); }
    // La gráfica es lo que más tarda: se abre ya, mientras se busca el escritorio. Al encender el PC quizá haya que esperar al Explorador.
    CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { Turn t; Renderer r; r.Device(); return 0; }, nullptr, 0, nullptr));
    DesktopHost d{}; bool found = G.saver; for (auto t0 = GetTickCount64(); !found && GetTickCount64() - t0 < 60000;) if (!(found = FindDesktop(d))) Sleep(30);
    if (!found && !FindDesktop(d, true)) { Log(L"No se encuentra el escritorio"); return 4; }
    WNDCLASSW wc{}; wc.lpfnWndProc = PlayerProc; wc.hInstance = hi; wc.lpszClassName = PLAYER_CLASS;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    for (auto& s : G.src) for (auto& o : s.out) {
        RECT r = mons[o.mon].rc;
        if (G.saver) { o.wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, PLAYER_CLASS, L"", WS_POPUP, r.left, r.top, o.w, o.h, nullptr, nullptr, hi, nullptr); continue; }
        MapWindowPoints(nullptr, d.parent, (POINT*)&r, 2); G.raised = d.raised;
        // Nace ya dentro del escritorio: nunca se ve una ventana suelta.
        o.wnd = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_NOPARENTNOTIFY | (d.raised ? WS_EX_LAYERED : 0), PLAYER_CLASS, L"",
                                WS_CHILD, r.left, r.top, o.w, o.h, d.parent, nullptr, hi, nullptr);
        if (!o.wnd) { Log(L"No se puede crear la ventana (%lu)", GetLastError()); return 5; }
        if (d.raised) { SetLayeredWindowAttributes(o.wnd, 0, 0, LWA_ALPHA); SetWindowPos(o.wnd, d.after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
    }
    // La imagen fija de Windows, debajo de todo: también del reproductor anterior mientras se cambia de fondo.
    if (d.raised && d.worker) SetWindowPos(d.worker, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    Trace(L"ventana");
    for (auto& s : G.src) CloseHandle(CreateThread(nullptr, 0, RenderThread, &s, 0, nullptr));
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    Sleep(300);
    return 0;
}

// ---------- Escenario ----------
// El mismo dibujante del escritorio dentro de las ventanas del programa: Light Creator, la portada y las muestras al pasar el ratón.
// Va en su propio hilo, así los botones responden aunque un fondo tarde en cargar, pero con la misma gráfica que la ventana: una segunda
// costaba decenas de megas. Lo que deja de verse suelta su memoria a los pocos segundos.
struct Stage {
    struct Said { int layer; std::string code; StageNote note; }; std::vector<Said> said;
    SRWLOCK lock = SRWLOCK_INIT; bool gone = false;
    std::wstring id; std::shared_ptr<const Creation> doc, touch; UINT w = 0, h = 0; double clock = -1, rate = 1; int fps = 30; float mx = .5f, my = .5f; bool in = false, show = false, play = true, relook = false, plain = false; int want = 0, fit = FIT_FILL;      // lo que pide la ventana
    int gen = 0, got = -1, frame = 0; bool ok = false; std::vector<LayerBox> boxes; double time = 0; float cost = 0;      // lo que contesta el hilo
    std::wstring did; UINT dw = 0, dh = 0; std::unique_ptr<Renderer> r; std::wstring rid; std::shared_ptr<const Creation> rdoc, rtouch; Renderer::Rt out; double last = 0, owed = 0, t = 0, next = 0, hid = 0; std::wstring tid;      // solo del hilo; out la lee también la ventana
};
static struct { HANDLE wake = nullptr; HWND tell = nullptr; SRWLOCK lock = SRWLOCK_INIT; std::vector<Stage*> all; volatile LONG told = 0, warm = 0; bool quiet = false, warmUp = false, listen = false, empty = true, tidy = false; SRWLOCK work = SRWLOCK_INIT; Com<ID3D11Query> done; } TH;      // done: avisa de que la gráfica ha acabado la imagen; work: tomado mientras se dibuja; empty: no queda nada que soltar
static double Clock() { static LARGE_INTEGER f; if (!f.QuadPart) QueryPerformanceFrequency(&f); LARGE_INTEGER q; QueryPerformanceCounter(&q); return double(q.QuadPart) / f.QuadPart; }
static bool Rehearse(Stage& g, const std::wstring& id, const std::shared_ptr<const Creation>& doc, const std::shared_ptr<const Creation>& touch) {      // deja listo lo que haya que dibujar, aprovechando lo que ya estaba
    std::vector<Surface> big(1); big[0].cw = 1920; big[0].ch = 1080; auto actor = [] { auto r = std::make_unique<Renderer>(); r->live = r->trial = true; return r; };
    if (doc) {
        if (doc == g.rdoc) return true; auto& a = doc->layers[0]; bool same = g.rdoc && g.r && g.rdoc->layers[0].style() == a.style() && g.rdoc->layers[0].text == a.text;
        if (!same) { auto n = actor(); n->noBars = true; if (g.r && g.rdoc) { n->arts = std::move(g.r->arts); } g.r.reset(); if (!n->Device() || !n->LoadMade(doc, big) || (n->isVideo && !n->Fetch())) return false; n->scale = 1; g.r = std::move(n); g.owed = 0; }
        else { auto& r = *g.r; if (g.rdoc->layers.size() != doc->layers.size()) r.words.clear(); r.made = doc; r.Study(); }      // si el fondo es el mismo solo cambian los datos
        g.rdoc = doc; g.rid.clear(); g.rtouch.reset(); return true;
    }
    if (g.rdoc || g.rid != id || !g.r) { auto n = actor(); n->isVideo = id.rfind(L"video:", 0) == 0; g.r.reset(); g.rdoc.reset(); g.rid.clear(); g.rtouch.reset(); if (id.empty() || !n->Device() || !n->LoadBare(id, big) || (n->isVideo && !n->Fetch())) return false; n->scale = 1; g.r = std::move(n); g.rid = id; g.owed = 0; if (g.tid != id) g.t = 0; g.tid = id; }
    if (touch != g.rtouch) { g.r->Redress(touch && Touched(*touch) ? touch : nullptr, big); g.r->scale = 1; g.rtouch = touch; } return true;
}
static void Perform(Stage& g, double now) {
    std::wstring id; std::shared_ptr<const Creation> doc, touch; UINT w, h; double clock, rate; float mx, my; bool in, play, relook, plain; int want, fit; { fit = g.fit; plain = g.plain; AcquireSRWLockShared(&g.lock); id = g.id; doc = g.doc; touch = g.touch; w = g.w; h = g.h; clock = g.clock; rate = g.rate; mx = g.mx; my = g.my; in = g.in; play = g.play; want = g.want; relook = g.relook; g.relook = false; ReleaseSRWLockShared(&g.lock); }
    double dt = std::clamp(now - g.last, 0., .2); g.last = now; if (w < 16 || h < 16 || (!doc && id.empty())) return; TH.empty = false; bool ok = (doc || id != L"original") && Rehearse(g, id, doc, touch); auto fail = [&] { AcquireSRWLockExclusive(&g.lock); g.ok = false; g.got = want; ReleaseSRWLockExclusive(&g.lock); }; if (!ok) { fail(); return; }
    auto& r = *g.r; if (relook && !doc) r.lively = !CfgIn(L"vida", id).empty(); if (relook && !doc) r.Paint(plain ? Look{} : LookOf(id)); if (clock >= 0) g.t = clock; else if (play) g.t += dt * rate; if (r.isVideo && play) { g.owed += dt * r.fps * rate; if (g.owed >= 1) { if (!r.Fetch(std::min(4, int(g.owed)))) { fail(); return; } g.owed -= int(g.owed); } }
    if (!g.out.t || g.out.w != w || g.out.h != h) { Renderer::Rt n; if (!r.Room(n, w, h)) { fail(); return; } AcquireSRWLockExclusive(&g.lock); g.out = n; g.gen++; ReleaseSRWLockExclusive(&g.lock); }
    Surface s; s.fit = fit; s.floor = h; s.w = s.cw = w; s.h = s.ch = h; s.rtv = g.out.r; double k = 1 - std::exp(-dt * 6), t0 = Clock(); { Turn turno; r.ctx->ClearState(); r.Use(s); r.mz += ((in && G.mouse ? 1 : 0) - r.mz) * k; r.mouse[0] = mx * 2 - 1; r.mouse[1] = 1 - my * 2; r.mouse[2] = float(r.mz); r.pressed = in && GetAsyncKeyState(VK_LBUTTON) < 0; r.DrawAll(kStartTime + g.t); r.ctx->ClearState(); if (D3D11_QUERY_DESC ask{D3D11_QUERY_EVENT}; TH.done || SUCCEEDED(G.dev->CreateQuery(&ask, TH.done.put()))) { r.ctx->End(TH.done); r.ctx->Flush(); } } double spent = Clock() - t0;
    // Se espera a que esté dibujada de verdad, y sin ocupar la gráfica: encargar otra antes llena la cola, y entonces los botones esperan a la cola entera.
    for (double end = Clock() + 1; TH.done && r.ctx->GetData(TH.done, nullptr, 0, 0) == S_FALSE && Clock() < end;) Sleep(1);
    AcquireSRWLockExclusive(&g.lock); g.ok = true; g.got = want; g.frame++; g.boxes = r.top && !doc ? r.top->boxes : r.boxes; if (auto& w = r.top && !doc ? r.top->shop : r.shop) { g.said.clear(); for (auto& h : w->hands) if (h->m.broken || !h->m.said.empty()) g.said.push_back({h->layer, h->was.code, {h->m.fault.line, h->m.broken ? h->m.fault.what : L"", h->m.said}}); } g.did = doc ? L"*" : id; g.dw = w; g.dh = h; g.time = g.t; g.cost += (float(spent * 1000) - g.cost) * .1f; ReleaseSRWLockExclusive(&g.lock); if (TH.tell && !InterlockedExchange(&TH.told, 1)) PostMessageW(TH.tell, WMA_FRAME, 0, 0);
}
// Lo que hace un rato que no se ve suelta su dibujante, y si no queda nada a la vista se devuelve todo lo prescindible.
static bool Sweep(const std::vector<Stage*>& all, double t, bool any) {
    bool left = false; for (auto g : all) if (g->r) { if (g->hid && t - g->hid > 3.5) { g->r.reset(); g->rid.clear(); g->rdoc.reset(); g->rtouch.reset(); AcquireSRWLockExclusive(&g->lock); if (!g->show) { g->out = {}; g->gen++; g->ok = false; g->got = -1; } ReleaseSRWLockExclusive(&g->lock); } else left |= g->hid > 0; } if (any || left || TH.empty) return left; TH.empty = true;
    AcquireSRWLockExclusive(&Sh.lock); Sh.Clear(); ReleaseSRWLockExclusive(&Sh.lock); AcquireSRWLockExclusive(&Sb.lock); Sb.Clear(); ReleaseSRWLockExclusive(&Sb.lock); if (G.dev) { Turn turno; G.ctx->ClearState(); G.ctx->Flush(); Com<IDXGIDevice3> d; if (SUCCEEDED(G.dev->QueryInterface(d.put()))) d->Trim(); }
    HEAP_OPTIMIZE_RESOURCES_INFORMATION o{HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION}; HeapSetInformation(nullptr, HeapOptimizeResources, &o, sizeof o); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); return false;
}
static DWORD WINAPI Theatre(void*) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); G.link.quit = CreateEventW(nullptr, TRUE, FALSE, nullptr); G.link.seen = CreateEventW(nullptr, TRUE, FALSE, nullptr); G.link.speed = 1; G.mouse = CfgInt(L"raton", 1); HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS); if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr); bool heard = false, ears = false; int step = 0;
    for (;;) {
        // La primera vez, Light Creator pasa todos los efectos por el controlador: los deja preparados en su propia caché del disco y no se quedan en memoria.
        if (TH.warmUp && TH.warm < 100) { AcquireSRWLockExclusive(&TH.work); int all = kFxCount + (int)std::size(kGenCode); if (!G.dev) step = all; for (int n = 0; n < 8 && step < all; n++, step++) { Com<ID3D11PixelShader> p; auto& c = step < kFxCount ? kFxCode[step] : kGenCode[step - kFxCount]; G.dev->CreatePixelShader(c.p, c.n, nullptr, p.put()); } InterlockedExchange(&TH.warm, step >= all ? 100 : step * 100 / all); ReleaseSRWLockExclusive(&TH.work); if (TH.warm < 100) continue; }
        std::vector<Stage*> now_; AcquireSRWLockExclusive(&TH.lock); for (auto it = TH.all.begin(); it != TH.all.end();) if ((*it)->gone) { delete *it; it = TH.all.erase(it); } else now_.push_back(*it++); ReleaseSRWLockExclusive(&TH.lock);
        AcquireSRWLockExclusive(&TH.work); double t = Clock(), next = 1e18; bool any = false, hears = TH.listen || G.style > 0; for (auto g : now_) { AcquireSRWLockShared(&g->lock); bool show = g->show && !TH.quiet && G.dev, news = g->want != g->got; double per = 1. / std::max(1, g->fps); ReleaseSRWLockShared(&g->lock); if (!show) { g->last = t; if (!g->hid) g->hid = t; continue; } g->hid = 0; any = true; if (g->r) hears |= g->r->Ears(); if (news || t >= g->next) { Perform(*g, t); g->next = std::max(t + per * .5, g->next + per); if (g->next < t) g->next = t + per;
                // Lo que no se mueve, o está en pausa, no se vuelve a dibujar; y lo que no se puede abrir no se reintenta en cada imagen.
                AcquireSRWLockShared(&g->lock); bool ok = g->ok, play = g->play, timed = g->clock >= 0, more = g->want != g->got; ReleaseSRWLockShared(&g->lock); bool watch = false; double calm = !ok ? 1 : timed && g->rate == 0 && !more ? 3 : timed || !g->r || more ? 0 : !play ? 2 : g->r->Calm(&watch); if (calm > .1 && !watch && !more) g->next = t + std::min(calm, 3.); } next = std::min(next, g->next); }
        // tidy: acabadas las muestras, los 94 efectos sobran; los que se usen se vuelven a crear al momento.
        next = std::max(next, Clock() + (Clock() - t) * .5); bool left = Sweep(now_, t, any);      // un tercio del tiempo, libre para la ventana: con una gráfica lenta no le quedaba nada
        if (std::exchange(TH.tidy, false) && G.dev) { AcquireSRWLockExclusive(&Sh.lock); Sh.fx.clear(); ReleaseSRWLockExclusive(&Sh.lock); { Turn turno; G.ctx->ClearState(); G.ctx->Flush(); } HEAP_OPTIMIZE_RESOURCES_INFORMATION o{HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION}; HeapSetInformation(nullptr, HeapOptimizeResources, &o, sizeof o); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); } ReleaseSRWLockExclusive(&TH.work);
        if (bool on = any && hears; on != heard) { heard = on; if (on && !ears) { ears = true; StartSound(&G.link); } if (on) SetEvent(G.link.seen); else { ResetEvent(G.link.seen); G.link.heard = {}; } }      // solo se escucha si hay a la vista algo que siga a la música
        if (next > 1e17) { WaitForSingleObject(TH.wake, left ? 1000 : INFINITE); continue; } LARGE_INTEGER d; d.QuadPart = -LONGLONG(std::max(0., next - Clock()) * 1e7) - 1; SetWaitableTimer(timer, &d, 0, nullptr, nullptr, FALSE); HANDLE w[] = {TH.wake, timer}; WaitForMultipleObjects(2, w, FALSE, 1000);
    }
}
// La ventana presta su gráfica, o la retira (nulo) antes de soltarla.
void StageLend(ID3D11Device* dev, ID3D11DeviceContext* ctx, ID2D1Multithread* lock) {
    AcquireSRWLockExclusive(&TH.work); AcquireSRWLockExclusive(&TH.lock); for (auto g : TH.all) { g->r.reset(); g->rid.clear(); g->rdoc.reset(); g->rtouch.reset(); AcquireSRWLockExclusive(&g->lock); g->out = {}; g->gen++; g->ok = false; g->got = -1; ReleaseSRWLockExclusive(&g->lock); } ReleaseSRWLockExclusive(&TH.lock); AcquireSRWLockExclusive(&Sh.lock); Sh.Clear(); ReleaseSRWLockExclusive(&Sh.lock); PixelShop::Clear();
    TH.done.reset(); G.dev.reset(); G.ctx.reset(); G.outer = nullptr; if (dev) { dev->AddRef(); *G.dev.put() = dev; ctx->AddRef(); *G.ctx.put() = ctx; G.outer = lock; G.slow = false; Com<ID3D11VideoDevice> v; Com<IDXGIDevice> dd; Com<IDXGIAdapter> a; DXGI_ADAPTER_DESC q{}; if (SUCCEEDED(dev->QueryInterface(dd.put())) && SUCCEEDED(dd->GetAdapter(a.put()))) a->GetDesc(&q); G.slow = q.VendorId == 0x1414; G.decodes = !G.slow && SUCCEEDED(dev->QueryInterface(v.put())); Com<ID3D10Multithread> mt; if (SUCCEEDED(dev->QueryInterface(mt.put()))) mt->SetMultithreadProtected(TRUE); }
    ReleaseSRWLockExclusive(&TH.work); if (TH.wake) SetEvent(TH.wake);
}
StageNote StageSays(Stage* g, int layer, const std::string& code) { StageNote r; if (!g) return r; AcquireSRWLockShared(&g->lock); for (auto& s : g->said) if (s.layer == layer && s.code == code) { r = s.note; break; } ReleaseSRWLockShared(&g->lock); return r; }
std::wstring StageFault(const std::string& code) { return PixelShop::Why(code); }
ID3D11Texture2D* StageTake(Stage* g) { AcquireSRWLockShared(&g->lock); auto t = g->out.t.p; if (t) t->AddRef(); ReleaseSRWLockShared(&g->lock); return t; }
void StageTidy() { TH.tidy = true; if (TH.wake) SetEvent(TH.wake); } void StageTune() { ReadFx(); TuneSound(); } void StagePlain(Stage* g, bool on);
void StageHeed() { InterlockedExchange(&TH.told, 0); }
void StageListen(bool on) { G.demo = on; if (TH.listen != on) { TH.listen = on; if (TH.wake) SetEvent(TH.wake); } }
template <class F> static void Ask(Stage* g, F f) { AcquireSRWLockExclusive(&g->lock); f(*g); g->want++; ReleaseSRWLockExclusive(&g->lock); if (TH.wake) SetEvent(TH.wake); }
void StageOpen(HWND tell) { TH.tell = tell; if (TH.wake) return; TH.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); CloseHandle(CreateThread(nullptr, 0, Theatre, nullptr, 0, nullptr)); }
void StageWarm() { TH.warmUp = true; if (TH.wake) SetEvent(TH.wake); } float StageWarmed() { return TH.warm / 100.f; }
Stage* StageNew(int fps) { auto g = new Stage; g->fps = fps; AcquireSRWLockExclusive(&TH.lock); TH.all.push_back(g); ReleaseSRWLockExclusive(&TH.lock); return g; }
void StageFree(Stage* g) { if (!g) return; g->show = false; g->gone = true; SetEvent(TH.wake); }
void StageQuiet(bool q) { if (TH.quiet == q) return; TH.quiet = q; if (q) TH.empty = false; if (TH.wake) SetEvent(TH.wake); }
void StageId(Stage* g, const std::wstring& id, std::shared_ptr<const Creation> touch) { if (!g->doc && g->id == id && g->touch == touch) return; Ask(g, [&](Stage& s) { s.id = id; s.doc.reset(); s.touch = touch; }); }
void StageDoc(Stage* g, std::shared_ptr<const Creation> c) { Ask(g, [&](Stage& s) { s.doc = c; }); }
void StageSize(Stage* g, UINT w, UINT h) { if (g->w == w && g->h == h) return; Ask(g, [&](Stage& s) { s.w = w; s.h = h; }); }
void StageFit(Stage* g, int fit) { if (g->fit != fit) Ask(g, [fit](Stage& s) { s.fit = fit; }); }
void StagePace(Stage* g, int fps) { g->fps = fps; }
void StagePlain(Stage* g, bool on) { if (g->plain != on) Ask(g, [on](Stage& s) { s.plain = on; s.relook = true; }); }
void StageShow(Stage* g, bool on) { if (g->show == on) return; g->show = on; SetEvent(TH.wake); }
void StageTime(Stage* g, double clock, bool play, double rate) { AcquireSRWLockExclusive(&g->lock); bool woke = g->play != play; g->clock = clock; g->play = play; g->rate = rate; if (woke) g->want++; ReleaseSRWLockExclusive(&g->lock); if (woke && TH.wake) SetEvent(TH.wake); }
void StageMouse(Stage* g, float x, float y, bool in) { AcquireSRWLockExclusive(&g->lock); g->mx = x; g->my = y; g->in = in; ReleaseSRWLockExclusive(&g->lock); }
void StageLookNow(Stage* g) { Ask(g, [](Stage& s) { s.relook = true; }); }
StageView StageSee(Stage* g) { AcquireSRWLockShared(&g->lock); StageView v{g->gen, g->frame, g->ok, g->got == g->want, (g->doc ? g->did == L"*" : g->did == g->id) && std::abs(double(g->dw) * g->h - double(g->dh) * g->w) < .02 * g->dw * std::max(1u, g->h), g->time, g->cost}; ReleaseSRWLockShared(&g->lock); InterlockedExchange(&TH.told, 0); return v; }
bool StageBox(Stage* g, int k, LayerBox& b) { AcquireSRWLockShared(&g->lock); bool ok = k >= 0 && k < (int)g->boxes.size() && g->boxes[k].w > 0; if (ok) b = g->boxes[k]; ReleaseSRWLockShared(&g->lock); return ok; }
float StageHeard(int k) { return k < 4 ? G.link.heard.mix[k] : G.link.heard.band[std::min(k - 4, 63)]; }

// Diagnóstico: compara, punto a punto, cada imagen del lector propio con la del de Windows durante algo más de una vuelta.
int RunCheck(const std::wstring& id) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); Renderer a, b; a.isVideo = b.isVideo = true; auto path = VideoPath(id.substr(6)); if (!a.Device() || !b.Device()) return 1; MFStartup(MF_VERSION, MFSTARTUP_LITE); G.media = CreateEventW(nullptr, TRUE, TRUE, nullptr); if (!a.Direct(path)) { Log(L"cotejo: este vídeo no va por el lector propio"); return 2; } b.plainRead = true; if (!b.Video(path)) return 1;
    if (wchar_t v[4]; GetEnvironmentVariableW(L"FONDO_PASO", v, 4)) a.stride = b.stride = std::max(1, _wtoi(v)); size_t n = a.stride > 1 ? a.reel->shots.size() / a.stride - 1 : std::min<size_t>(a.reel->shots.size() + 40, 1500), bad = 0, first = 0; int worst = 0; Com<ID3D11Texture2D> st[2]; Log(L"cotejo: %ux%u, colores %s", a.visW, a.visH, std::equal(a.base, a.base + 12, b.base, [](float x, float y) { return std::abs(x - y) < 1e-4; }) ? L"iguales" : L"DISTINTOS");
    for (size_t k = 0; k < n; k++) {
        if (!a.Fetch() || !b.Fetch() || !a.reel) { Log(L"cotejo: se corta en %u", UINT(k)); return 1; } Com<ID3D11Texture2D> t = a.reel->avc.tex; IMFMediaBuffer* mb = nullptr; b.held->GetBufferByIndex(0, &mb); Com<IMFDXGIBuffer> dx; mb->QueryInterface(dx.put()); mb->Release(); Com<ID3D11Texture2D> t2; UINT s2 = 0; dx->GetResource(IID_PPV_ARGS(t2.put())); dx->GetSubresourceIndex(&s2); D3D11_MAPPED_SUBRESOURCE m[2]; ID3D11Texture2D* from[2] = {t, t2}; UINT sl[2] = {a.frameSlice, s2}; D3D11_TEXTURE2D_DESC d[2];
        for (int i = 0; i < 2; i++) { from[i]->GetDesc(&d[i]); if (!st[i]) { auto q = d[i]; q.ArraySize = 1; q.BindFlags = q.MiscFlags = 0; q.Usage = D3D11_USAGE_STAGING; q.CPUAccessFlags = D3D11_CPU_ACCESS_READ; a.dev->CreateTexture2D(&q, nullptr, st[i].put()); } a.ctx->CopySubresourceRegion(st[i], 0, 0, 0, 0, from[i], sl[i], nullptr); } for (int i = 0; i < 2; i++) if (FAILED(a.ctx->Map(st[i], 0, D3D11_MAP_READ, 0, &m[i]))) return 1;
        int top = 0; for (UINT pass = 0; pass < 2; pass++) for (UINT y = 0; y < (pass ? a.visH / 2 : a.visH); y++) { auto p = (BYTE*)m[0].pData + (pass ? d[0].Height + y : y) * size_t(m[0].RowPitch), q = (BYTE*)m[1].pData + (pass ? d[1].Height + y : y) * size_t(m[1].RowPitch); if (memcmp(p, q, a.visW)) for (UINT x = 0; x < a.visW; x++) top = std::max(top, std::abs(p[x] - q[x])); }
        if (top) { if (!bad++) first = k; worst = std::max(worst, top); } a.ctx->Unmap(st[0], 0); a.ctx->Unmap(st[1], 0);
    }
    Log(L"cotejo: %u imágenes, %u distintas (la primera, %u), diferencia máxima %d de 255", UINT(n), UINT(bad), UINT(first), worst); return bad ? 3 : 0;
}
int RunShot(const std::wstring& id, const std::wstring& out, double time, int w, int h, int fit) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    // Una foto nunca tarda esto ni ocupa tanto: si pasa, el archivo está hecho para fastidiar
    CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { Sleep(90000); TerminateProcess(GetCurrentProcess(), 1); return 0; }, nullptr, 0, nullptr)); if (HANDLE j = CreateJobObjectW(nullptr, nullptr)) { JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY | JOB_OBJECT_LIMIT_ACTIVE_PROCESS; li.BasicLimitInformation.ActiveProcessLimit = 1; li.ProcessMemoryLimit = SIZE_T(3) << 30; SetInformationJobObject(j, JobObjectExtendedLimitInformation, &li, sizeof li); AssignProcessToJobObject(j, GetCurrentProcess()); }
    Renderer r; int flags = 0; bool raw = w < 16;      // sin medidas: el vídeo entero tal cual, para la miniatura
    r.isVideo = id.rfind(L"video:", 0) == 0; if (w < 16 || h < 16) { w = GetSystemMetrics(SM_CXSCREEN); h = GetSystemMetrics(SM_CYSCREEN); }
    r.cpu = r.isVideo || IsPicture(id) || IsCreation(id); r.sample = w <= 640;      // cargar el controlador de la gráfica cuesta más de un segundo; para una sola imagen no compensa
    Trace(L"captura"); if (!r.Device()) return 1; Trace(L"dispositivo");
    std::vector<Surface> to(1); to[0].cw = w; to[0].ch = h; to[0].fit = fit; if (!r.Load(id, to)) return 1; r.fit = fit; Trace(L"contenido");
    if (r.isVideo) {
        // La imagen entera, sin recortar: Windows la encaja en cada pantalla igual que el reproductor.
        if (!r.Fetch()) return 1; if (raw) { r.top.reset(); r.Paint({}); double z = std::min(1., 3840. / std::max(r.visW, r.visH)); w = std::max(16, int(r.visW * z)); h = std::max(16, int(r.visH * z)); }
        double big = 0; for (auto& m : Monitors()) big = std::max(big, double(m.rc.right - m.rc.left) * (m.rc.bottom - m.rc.top));
        if (Layout() == LAY_SPAN) { RECT a = Bounds(Monitors()); big = std::max(big, double(a.right - a.left) * (a.bottom - a.top)); }
        if (r.turn || r.hdr) flags |= SHOT_CONVERT;
        if (double(r.visW) * r.visH > big * 1.3 || r.fps > TopFps() * 1.3) flags |= SHOT_HEAVY;
    }
    if (!r.Offscreen(UINT(w * r.scale), UINT(h * r.scale))) return 1;
    if (wchar_t t[4]; GetEnvironmentVariableW(L"FONDO_MUSICA", t, 4)) {      // para probar y fotografiar los efectos sin que suene nada
        auto& oye = G.link.heard; r.live = true; G.style = CfgInt(L"barras", 0); G.tint = CfgInt(L"tono", 0); oye.show = 1; for (int b = 0; b < 64; b++) oye.band[b] = float((.35 + .65 * std::exp(-b * .035)) * (.45 + .55 * std::abs(std::sin(b * .9) * std::cos(b * .37)))); oye.mix[0] = .7f; oye.mix[1] = .5f; oye.mix[2] = .3f; oye.mix[3] = .5f;
    }
    r.DrawAll(time < 0 ? kStartTime : time);
    if (GetEnvironmentVariableW(L"FONDO_ESTRICTO", nullptr, 0)) if (auto f = (r.top ? *r.top : r).Faults(); !f.empty()) { Log(L"%s: %s", id.c_str(), f.c_str()); return 7; }      // en las pruebas, un guion con fallos no pasa
    D3D11_TEXTURE2D_DESC d; r.target->GetDesc(&d); d.BindFlags = 0; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Com<ID3D11Texture2D> st; if (FAILED(r.dev->CreateTexture2D(&d, nullptr, st.put()))) return 1;
    r.ctx->CopyResource(st, r.target);
    D3D11_MAPPED_SUBRESOURCE m; if (FAILED(r.ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) return 1;
    Trace(L"dibujado");
    Com<IWICImagingFactory> f; Com<IWICBitmap> b; Com<IWICFormatConverter> cv; Com<IWICStream> s; Com<IWICBitmapEncoder> e; Com<IWICBitmapFrameEncode> fr; Com<IPropertyBag2> bag; Com<IWICBitmapScaler> z;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put())))) return 1;
    f->CreateBitmapFromMemory(d.Width, d.Height, GUID_WICPixelFormat32bppBGR, m.RowPitch, m.RowPitch * d.Height, (BYTE*)m.pData, b.put());
    f->CreateBitmapScaler(z.put());
    f->CreateStream(s.put());
    if (!b || FAILED(z->Initialize(b, w, h, WICBitmapInterpolationModeLinear)) || FAILED(s->InitializeFromFilename(out.c_str(), GENERIC_WRITE))) return 1;
    f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, e.put()); e->Initialize(s, WICBitmapEncoderNoCache);
    e->CreateNewFrame(fr.put(), bag.put());
    PROPBAG2 opt{}; opt.pstrName = (LPOLESTR)L"ImageQuality"; VARIANT v; VariantInit(&v); v.vt = VT_R4; v.fltVal = .95f;
    bag->Write(1, &opt, &v); fr->Initialize(bag); fr->SetSize(w, h);
    WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR; fr->SetPixelFormat(&pf);
    f->CreateFormatConverter(cv.put()); cv->Initialize(z, pf, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom);
    bool ok = SUCCEEDED(fr->WriteSource(cv, nullptr)) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit());
    Trace(L"guardado"); ExitProcess(!ok ? 1 : flags ? 10 + flags : 0);
}

// Un fondo convertido en vídeo MP4, para llevarlo al móvil o publicarlo. Va imagen a imagen, sin prisa ni saltos, y el final se funde con el
// principio: se puede repetir sin que se note. Lo que depende del momento (reloj, ratón, música) se queda fuera; sonido no lleva.
int RunFilm(const std::wstring& id, const std::wstring& out, double secs, int w, int h, int fps) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); auto pipe = GetStdHandle(STD_OUTPUT_HANDLE); w = std::clamp(w > 0 ? w : 1920, 128, 3840) & ~1; h = std::clamp(h > 0 ? h : 1080, 128, 3840) & ~1; fps = std::clamp(fps > 0 ? fps : 30, 10, 60);
    Renderer r; r.isVideo = id.rfind(L"video:", 0) == 0; r.noBars = true; r.live = IsPicture(id); G.mouse = 0; if (!r.Device()) return 1; CHECK(MFStartup(MF_VERSION, MFSTARTUP_LITE)); std::vector<Surface> to(1); to[0].cw = w; to[0].ch = h; to[0].fit = FIT_FILL; if (!r.Load(id, to) || (r.isVideo && !r.Fetch())) return 1; r.scale = 1; r.fit = FIT_FILL; if (!r.Offscreen(w, h)) return 1;
    double own = r.made ? r.made->loop() : 0; if (secs <= 0) secs = own > .05 ? own : r.isVideo && r.length > 0 ? r.length : 12; secs = std::clamp(secs, 1., 120.); int n = int(std::lround(secs * fps)), melt = r.isVideo ? 0 : std::min(fps, n / 3);
    Com<ID3D11Texture2D> st; { D3D11_TEXTURE2D_DESC d; r.target->GetDesc(&d); d.BindFlags = 0; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; CHECK(r.dev->CreateTexture2D(&d, nullptr, st.put())); }
    size_t row = size_t(w) * 4; auto shoot = [&](int i, std::vector<BYTE>& px) { px.resize(row * h); r.DrawAll(kStartTime + double(i) / fps); r.ctx->CopyResource(st, r.target); D3D11_MAPPED_SUBRESOURCE m; if (FAILED(r.ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) return false; for (int y = 0; y < h; y++) memcpy(&px[row * y], (BYTE*)m.pData + size_t(m.RowPitch) * y, row); r.ctx->Unmap(st, 0); return true; };
    auto tmp = out + L".parcial.mp4"; Com<IMFSinkWriter> film; DWORD track = 0;
    auto open = [&](bool chip) -> HRESULT {      // primero con la gráfica; si su codificador no quiere, con el procesador
        film.reset(); Com<IMFAttributes> a; Com<IMFMediaType> o, in; HRESULT hr = MFCreateAttributes(a.put(), 2); if (FAILED(hr)) return hr; a->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, chip); a->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE); if (FAILED(hr = MFCreateSinkWriterFromURL(tmp.c_str(), nullptr, a, film.put()))) return hr;
        MFCreateMediaType(o.put()); MFCreateMediaType(in.put()); for (IMFMediaType* t : {o.p, in.p}) { t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive); MFSetAttributeSize(t, MF_MT_FRAME_SIZE, w, h); MFSetAttributeRatio(t, MF_MT_FRAME_RATE, fps, 1); MFSetAttributeRatio(t, MF_MT_PIXEL_ASPECT_RATIO, 1, 1); t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709); t->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709); t->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709); t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235); }
        o->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264); o->SetUINT32(MF_MT_AVG_BITRATE, UINT32(std::clamp(double(w) * h * fps * .16, 2e6, 6e7))); o->SetUINT32(MF_MT_MPEG2_PROFILE, 100); in->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12); in->SetUINT32(MF_MT_DEFAULT_STRIDE, w); in->SetUINT32(MF_MT_FIXED_SIZE_SAMPLES, TRUE); in->SetUINT32(MF_MT_SAMPLE_SIZE, UINT32(w) * h * 3 / 2);
        if (FAILED(hr = film->AddStream(o, &track)) || FAILED(hr = film->SetInputMediaType(track, in, nullptr))) return hr; return film->BeginWriting();
    };
    HRESULT hr = open(true); if (FAILED(hr)) { Log(L"vídeo: la gráfica no codifica (0x%08lX)", hr); hr = open(false); } auto fail = [&](const wchar_t* what, HRESULT why) { Log(L"vídeo: %s, 0x%08lX", what, why); film.reset(); DeleteFileW(tmp.c_str()); return 1; }; if (FAILED(hr)) return fail(L"no se puede codificar", hr);
    std::vector<BYTE> px, end; double owed = 0; int told = -1;
    for (int i = 0; i < n; i++) {
        if (!shoot(i, px)) return fail(L"no se puede leer la imagen", r.dev->GetDeviceRemovedReason()); if (i < melt) { if (!shoot(n + i, end)) return fail(L"no se puede leer la imagen", r.dev->GetDeviceRemovedReason()); int k = i * 256 / melt; for (size_t q = 0; q < px.size(); q++) px[q] = BYTE((px[q] * k + end[q] * (256 - k)) >> 8); }
        if (r.isVideo) for (owed += r.fps / fps; owed >= .999; owed--) if (!r.Fetch()) return fail(L"el original se corta", E_FAIL);
        DWORD size = DWORD(w) * h * 3 / 2; Com<IMFMediaBuffer> b; Com<IMFSample> s; BYTE* p; if (FAILED(hr = MFCreateMemoryBuffer(size, b.put())) || FAILED(hr = b->Lock(&p, nullptr, nullptr))) return fail(L"sin memoria", hr);
        for (int y = 0; y < h; y++) { auto c = &px[row * y]; auto l = p + size_t(w) * y; for (int x = 0; x < w; x++, c += 4) l[x] = BYTE(((16 * c[0] + 157 * c[1] + 47 * c[2] + 128) >> 8) + 16); }
        for (int y = 0; y < h / 2; y++) { auto c = &px[row * y * 2], d = c + row; auto l = p + size_t(w) * (h + y); for (int x = 0; x < w; x += 2, c += 8, d += 8) { int B = c[0] + c[4] + d[0] + d[4], V = c[1] + c[5] + d[1] + d[5], R = c[2] + c[6] + d[2] + d[6]; l[x] = BYTE(((112 * B - 86 * V - 26 * R + 512) >> 10) + 128); l[x + 1] = BYTE(((-10 * B - 102 * V + 112 * R + 512) >> 10) + 128); } }
        b->Unlock(); b->SetCurrentLength(size); MFCreateSample(s.put()); s->AddBuffer(b); s->SetSampleTime(LONGLONG(i) * 10000000 / fps); s->SetSampleDuration(10000000 / fps); if (FAILED(hr = film->WriteSample(track, s))) return fail(L"no se puede escribir", hr);
        if (int now = i * 100 / n; now != told) { told = now; char t[8]; DWORD did; int c = sprintf_s(t, "%d\n", now); if (pipe) WriteFile(pipe, t, c, &did, nullptr); }
    }
    if (FAILED(hr = film->Finalize())) return fail(L"no se puede terminar", hr); film.reset(); if (!MoveFileExW(tmp.c_str(), out.c_str(), MOVEFILE_REPLACE_EXISTING)) return fail(L"no se puede guardar ahí", HRESULT_FROM_WIN32(GetLastError())); ExitProcess(0);
}

// Diagnóstico: coste real de una imagen, sin pantalla de por medio. Lo apunta en registro.txt.
int RunBench(const std::wstring& id, int wide, int high) {      // --medir "fondo" [3840 2160]
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Renderer r; r.live = true; r.isVideo = id.rfind(L"video:", 0) == 0; if (!r.Device() || !r.Load(id, {Surface{}}) || (r.isVideo && !r.Fetch()) || !r.Offscreen(UINT(wide * r.scale), UINT(high * r.scale))) return 1;
    Com<ID3D11Query> dj, a, b; D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT}; r.dev->CreateQuery(&q, dj.put());
    q.Query = D3D11_QUERY_TIMESTAMP; r.dev->CreateQuery(&q, a.put()); r.dev->CreateQuery(&q, b.put());
    std::vector<double> gpu; const int N = 480; ULONG64 c0 = 0, c1 = 0;
    for (int i = 0; i < N * 2; i++) {
        if (i == N) QueryThreadCycleTime(GetCurrentThread(), &c0);
        ULONG64 x; QueryThreadCycleTime(GetCurrentThread(), &x);
        if (r.isVideo && !r.Fetch()) return 1; r.ctx->Begin(dj); r.ctx->End(a); r.DrawAll(8.0 * (i % N) / N); r.ctx->End(b); r.ctx->End(dj); r.ctx->Flush();
        ULONG64 y; QueryThreadCycleTime(GetCurrentThread(), &y); if (i >= N) c1 += y - x;
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d; UINT64 t0, t1;
        while (r.ctx->GetData(dj, &d, sizeof d, 0) == S_FALSE) SwitchToThread();
        while (r.ctx->GetData(a, &t0, 8, 0) == S_FALSE || r.ctx->GetData(b, &t1, 8, 0) == S_FALSE) SwitchToThread();
        if (i >= N && !d.Disjoint) gpu.push_back((t1 - t0) * 1e6 / d.Frequency);
    }
    std::sort(gpu.begin(), gpu.end());
    if (gpu.size() > 10) Log(L"%s: gráfica %.0f µs por imagen (mediana; mínimo %.0f), procesador %.0f mil ciclos", id.c_str(), gpu[gpu.size() / 2], gpu[gpu.size() / 20], c1 / 1e3 / N);
    ExitProcess(0);
}

// Importador. Lo normal es que añadir sea inmediato: si la gráfica entiende el vídeo, se usa tal cual (con un enlace al
// archivo, que no copia ni ocupa nada). Lo que gastaría de más se convierte después, en segundo plano y una sola vez.
#include "common.h"
#include "comunidad.h"
#include "dentro.h"
#include "filtros.h"
#include "malla.h"
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <map>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <d3d11_4.h>
#include <wincodec.h>
#include <shlobj_core.h>
#include <memory>

// Primero junto al programa, si esa carpeta es la suya y no la de descargas, donde cualquiera puede dejar un ffmpeg.exe; después, la primera copia del PATH que se pueda abrir de verdad.
std::wstring Tool(const wchar_t* exe, bool beside) {
    auto usable = [](const std::wstring& p) {
        HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_EXECUTE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        CloseHandle(h); return true;
    };
    if (beside) for (auto& d : {BaseDir(), ToolDir()}) if ((d == ToolDir() || Installed()) && usable(d + exe)) return d + exe;
    std::wstring path(32767, 0); path.resize(GetEnvironmentVariableW(L"PATH", path.data(), (DWORD)path.size()));
    // También la ruta guardada en Windows: si se acaba de instalar, la de este proceso aún no lo sabe.
    std::wstring user(32767, 0); DWORD bytes = 65534; if (!RegGetValueW(HKEY_CURRENT_USER, L"Environment", L"Path", RRF_RT_REG_SZ, nullptr, user.data(), &bytes)) path += L";" + std::wstring(user.c_str());
    for (size_t i = 0; i < path.size();) {
        auto e = std::min(path.find(L';', i), path.size());
        auto dir = path.substr(i, e - i); i = e + 1;
        if (dir.size() > 2 && dir.front() == L'"') dir = dir.substr(1, dir.size() - 2);
        if (dir.size() < 3 || dir[1] != L':') continue;      // solo rutas absolutas
        if (dir.back() != L'\\') dir += L'\\';
        if (usable(dir + exe)) return dir + exe;
    }
    return L"";
}

std::wstring ToolDir() { return DataDir() + L"herramientas\\"; }
static std::wstring Lower(std::wstring s) { for (auto& c : s) c = towlower(c); return s; }

// Ejecuta sin ventana; entrega cada línea de salida.
int Run(const std::wstring& exe, const std::wstring& args, HANDLE cancel, const std::function<void(const std::string&)>& line, bool errors) {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE rd, wr; if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, 3, &sa, OPEN_EXISTING, 0, nullptr);
    // Solo se heredan estos dos identificadores.
    HANDLE inherit[] = {wr, nul}; SIZE_T n = 0; bool own = exe == ExePath(); DWORD alone = PROCESS_CREATION_CHILD_PROCESS_RESTRICTED;      // otra copia de este programa, que abre archivos de fuera: como el reproductor, no puede poner en marcha nada
    InitializeProcThreadAttributeList(nullptr, 2, 0, &n);
    std::vector<BYTE> mem(n); auto al = (LPPROC_THREAD_ATTRIBUTE_LIST)mem.data();
    InitializeProcThreadAttributeList(al, 2, 0, &n); if (own) UpdateProcThreadAttribute(al, 0, PROC_THREAD_ATTRIBUTE_CHILD_PROCESS_POLICY, &alone, sizeof alone, nullptr, nullptr);
    UpdateProcThreadAttribute(al, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof inherit, nullptr, nullptr);
    STARTUPINFOEXW si{}; si.StartupInfo.cb = sizeof si; si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdOutput = wr; si.StartupInfo.hStdError = errors ? wr : nul; si.StartupInfo.hStdInput = nul; si.lpAttributeList = al;
    PROCESS_INFORMATION pi{}; std::wstring cmd = L"\"" + exe + L"\" " + args;
    HANDLE job = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_PROCESS_MEMORY; li.ProcessMemoryLimit = SIZE_T(own ? 3 : 6) << 30; wchar_t sys[MAX_PATH] = L""; GetSystemDirectoryW(sys, MAX_PATH);      // los ayudantes se abren en la carpeta de Windows: buscan programas en la suya, y podría ser la de descargas
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
    BOOL ok = CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE,
        // La primera imagen la está esperando el usuario: solo las conversiones ceden el paso.
        CREATE_NO_WINDOW | (own ? 0 : BELOW_NORMAL_PRIORITY_CLASS) | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, nullptr, own ? nullptr : sys, &si.StartupInfo, &pi);
    DeleteProcThreadAttributeList(al); CloseHandle(wr); CloseHandle(nul);
    if (!ok) { Log(L"No se pudo abrir %s (error %lu)", exe.c_str(), GetLastError()); CloseHandle(rd); CloseHandle(job); return -1; }
    AssignProcessToJobObject(job, pi.hProcess); ResumeThread(pi.hThread);
    // Se mira la salida sin quedarse esperándola: un programa callado se puede parar igual, y si termina dejando algún hijo
    // suelto con la salida abierta no nos quedamos colgados con él.
    std::string acc; char buf[4096]; DWORD got, ready = 0; bool stop = false, over = false; HANDLE w[] = {pi.hProcess, cancel};
    for (;;) {
        bool open = PeekNamedPipe(rd, nullptr, 0, nullptr, &ready, nullptr);
        if (open && ready) {
            if (!ReadFile(rd, buf, sizeof buf, &got, nullptr) || !got) break;
            acc.append(buf, got);
            for (size_t e; (e = acc.find_first_of("\r\n")) != acc.npos; acc.erase(0, e + 1)) if (e) line(acc.substr(0, e));
        } else if (over) break;
        if (cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0) { stop = true; break; }
        if (!ready || !open) over = WaitForMultipleObjects(cancel ? 2 : 1, w, FALSE, open ? 40 : INFINITE) == WAIT_OBJECT_0;
    }
    if (stop) TerminateJobObject(job, 99);
    if (!acc.empty() && !stop) line(acc);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(rd); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); CloseHandle(job);
    if (code && !stop) Log(L"Código %lu en: %s", code, args.substr(0, args.find(L"http")).c_str());      // los enlaces pueden llevar claves dentro
    return stop ? 99 : (int)code;
}

// Nombre legible a partir del archivo: sin guiones bajos, corchetes ni etiquetas de resolución.
static std::wstring FreeName(const std::wstring& src) {
    auto s = src.substr(src.find_last_of(L"\\/") + 1), own = std::wstring(); if (auto dot = s.find_last_of(L'.'); dot != s.npos && dot) { own = s.substr(dot); s.resize(dot); }
    std::wstring c, word; int depth = 0; s += L' ';
    for (auto ch : s) {
        if (ch == L'[' || ch == L'(') depth++;
        if (!depth && (iswalnum(ch) || ch == L'-' || ch == L'\'')) { word += ch; continue; }
        if ((ch == L']' || ch == L')') && depth) depth--;
        if (word.empty()) continue;
        auto l = Lower(word); bool junk = false;
        for (auto j : {L"1080p", L"1440p", L"2160p", L"720p", L"480p", L"4k", L"2k", L"8k", L"uhd", L"fhd", L"60fps", L"30fps", L"120fps", L"x264", L"x265", L"h264", L"h265", L"hevc", L"livewallpaper", L"mylivewallpapers", L"moewalls", L"com"}) junk |= l == j;
        if (!junk && word != L"-") c += (c.empty() ? L"" : L" ") + word;
        word.clear();
    }
    if (c.size() > 60) c.resize(60);
    while (!c.empty() && c.back() == L' ') c.pop_back();
    if (c.empty()) c = Tr(L"Fondo", L"Wallpaper");
    auto n = c; auto taken = [&](const std::wstring& x) { if (!own.empty() && Exists(LibraryDir() + x + own)) return true;      // puede ser el propio archivo que se añade, dejado a mano en la carpeta
        for (auto e : {L".jpg", L".jpeg", L".png", L".bmp", L".parcial", L".crea"}) if (Exists(LibraryDir() + x + e)) return true; return !VideoPath(x).empty(); };
    for (int k = 2; taken(n); k++) n = c + L" " + std::to_wstring(k);
    return n;
}

#define MUST(x) if (HRESULT hr_ = (x); FAILED(hr_)) return hr_

// La gráfica, compartida entre quien lee el vídeo y quien lo escribe: la imagen no pasa por la memoria principal.
static Com<IMFDXGIDeviceManager> Gpu() {
    Com<IMFDXGIDeviceManager> m; if (GetEnvironmentVariableW(L"FONDO_SIN_GRAFICA", nullptr, 0)) return m;
    Com<ID3D11Device> d; Com<ID3D10Multithread> mt; UINT token = 0;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_VIDEO_SUPPORT | D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, d.put(), nullptr, nullptr))) return m;
    if (SUCCEEDED(d->QueryInterface(mt.put()))) mt->SetMultithreadProtected(TRUE);
    if (FAILED(MFCreateDXGIDeviceManager(&token, m.put())) || FAILED(m->ResetDevice(d, token))) m.reset();
    return m;
}
static void Describe(IMFMediaType* m, const GUID& s, UINT32 w, UINT32 h) {
    m->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); m->SetGUID(MF_MT_SUBTYPE, s); MFSetAttributeSize(m, MF_MT_FRAME_SIZE, w, h);
    MFSetAttributeRatio(m, MF_MT_PIXEL_ASPECT_RATIO, 1, 1); m->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    m->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709); m->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
}
// MP4 con H.264: lo que cualquier gráfica de los últimos quince años reproduce sin esfuerzo.
struct Writer {
    Com<IMFSinkWriter> w; DWORD st = 0; double period = 1 / 30.;
    HRESULT Open(const std::wstring& path, UINT32 ow, UINT32 oh, double fps, IMFMediaType* input, IMFDXGIDeviceManager* gpu, double rate = 0) {      // rate: bits por segundo; cero, los que hagan falta
        Com<IMFAttributes> a; Com<IMFMediaType> enc, in; period = 1 / fps; UINT32 r = UINT32(fps * 1000 + .5); MUST(MFCreateAttributes(a.put(), 4)); a->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
        if (gpu) { a->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE); a->SetUnknown(MF_SINK_WRITER_D3D_MANAGER, gpu); }
        MUST(MFCreateSinkWriterFromURL(path.c_str(), nullptr, a, w.put()));
        MUST(MFCreateMediaType(enc.put())); Describe(enc, MFVideoFormat_H264, ow, oh); MFSetAttributeRatio(enc, MF_MT_FRAME_RATE, r, 1000);
        enc->SetUINT32(MF_MT_AVG_BITRATE, UINT32(rate > 0 ? rate : std::clamp(double(ow) * oh * fps * .25, 2e6, 40e6))); enc->SetUINT32(MF_MT_MPEG2_PROFILE, 100); enc->SetUINT32(MF_MT_MAX_KEYFRAME_SPACING, std::max(30u, UINT32(fps * 2 + .5))); MUST(w->AddStream(enc, &st));
        if (!input) { MUST(MFCreateMediaType(in.put())); Describe(in, MFVideoFormat_NV12, ow, oh); input = in; }
        MFSetAttributeRatio(input, MF_MT_FRAME_RATE, r, 1000); MUST(w->SetInputMediaType(st, input, nullptr)); return w->BeginWriting();
    }
    HRESULT Put(IMFSample* s, double at) { s->SetSampleTime(LONGLONG(at * 1e7)); s->SetSampleDuration(LONGLONG(period * 1e7)); return w->WriteSample(st, s); }
    HRESULT Put(const BYTE* nv12, size_t bytes, double at) {
        Com<IMFMediaBuffer> b; Com<IMFSample> s; BYTE* o; MUST(MFCreateMemoryBuffer(DWORD(bytes), b.put())); MUST(b->Lock(&o, nullptr, nullptr)); memcpy(o, nv12, bytes); b->Unlock(); b->SetCurrentLength(DWORD(bytes));
        MUST(MFCreateSample(s.put())); s->AddBuffer(b); return Put(s, at);
    }
};
static bool Stopped(HANDLE cancel) { return cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0; }

// Convierte con lo que trae Windows. Con gráfica lo hace todo ella; si algo falla se repite solo con el procesador.
static HRESULT Convert(const std::wstring& src, const std::wstring& tmp, bool smooth, int limit, int W, int H, IMFDXGIDeviceManager* gpu, ProgressFn fn, void* ctx, HANDLE cancel, double rate) {
    const DWORD V = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    Com<IMFAttributes> at; Com<IMFSourceReader> rd; Com<IMFMediaType> in, t; MUST(MFCreateAttributes(at.put(), 4));
    at->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
    if (gpu) { at->SetUnknown(MF_SOURCE_READER_D3D_MANAGER, gpu); at->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE); }
    MUST(MFCreateSourceReaderFromURL(src.c_str(), at, rd.put()));
    rd->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE); MUST(rd->SetStreamSelection(V, TRUE)); MUST(rd->GetNativeMediaType(V, 0, in.put()));
    UINT32 w = 0, h = 0, n = 0, d = 0; MUST(MFGetAttributeSize(in, MF_MT_FRAME_SIZE, &w, &h)); if (!w || !h) return E_FAIL;
    MFGetAttributeRatio(in, MF_MT_FRAME_RATE, &n, &d); UINT32 turn = MFGetAttributeUINT32(in, MF_MT_VIDEO_ROTATION, 0); double fps = n && d ? double(n) / d : 30, dur = 0;
    PROPVARIANT pv; PropVariantInit(&pv); if (SUCCEEDED(rd->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &pv))) dur = pv.uhVal.QuadPart / 1e7;
    if (turn == 90 || turn == 270) std::swap(w, h);
    smooth = smooth && dur > 4; double z = std::min(1.0, std::max(double(W) / w, double(H) / h)), out = std::min(fps, double(limit));
    UINT32 ow = std::max(1u, UINT32(std::lround(w * z / 2))) * 2, oh = std::max(1u, UINT32(std::lround(h * z / 2))) * 2;
    MUST(MFCreateMediaType(t.put())); Describe(t, MFVideoFormat_NV12, ow, oh); MUST(rd->SetCurrentMediaType(V, nullptr, t));
    Com<IMFMediaType> nv; MUST(rd->GetCurrentMediaType(V, nv.put())); Writer wr; MUST(wr.Open(tmp, ow, oh, out, nv, gpu, rate));
    std::vector<std::vector<BYTE>> head; double first = -1, next = 0, period = 1 / out; int last = -1; const size_t bytes = size_t(ow) * oh * 3 / 2; std::vector<BYTE> mix(smooth ? bytes : 0);
    auto read = [&](IMFSample* s, auto use) -> HRESULT { Com<IMFMediaBuffer> b; BYTE* a; DWORD len; MUST(s->ConvertToContiguousBuffer(b.put())); MUST(b->Lock(&a, nullptr, &len)); if (len >= bytes) use(a); b->Unlock(); return len >= bytes ? S_OK : E_FAIL; };
    for (;;) {
        if (Stopped(cancel)) return E_ABORT;
        DWORD fl = 0; LONGLONG ts = 0; Com<IMFSample> s; MUST(rd->ReadSample(V, 0, nullptr, &fl, &ts, s.put()));
        if (fl & MF_SOURCE_READERF_ERROR) return E_FAIL;
        if (s) {
            double now = ts / 1e7; if (first < 0) first = now;
            now -= first; if (now < next - period / 4) continue;      // de 60 a 30 se queda una de cada dos: movimiento uniforme
            next = std::max(next + period, now + period / 2);
            if (smooth && now < 1) { MUST(read(s, [&](BYTE* a) { head.emplace_back(a, a + bytes); })); continue; }
            double k = now - (dur - 1), to = now - (smooth ? 1 : 0);
            if (smooth && k > 0 && !head.empty()) {      // bucle suave: el último segundo se funde con el primero, que se ha guardado aparte
                auto& q = head[std::min(size_t(k / period + .5), head.size() - 1)]; int m = int(std::min(k, 1.0) * 256);
                MUST(read(s, [&](BYTE* a) { for (size_t i = 0; i < bytes; i++) mix[i] = BYTE((a[i] * (256 - m) + q[i] * m) >> 8); })); MUST(wr.Put(mix.data(), bytes, to));
            } else MUST(wr.Put(s, to));
            int p = dur > 0 ? std::clamp(int(now * 100 / dur), 0, 99) : 0; if (p != last && fn) fn(last = p, ctx);
        }
        if (fl & MF_SOURCE_READERF_ENDOFSTREAM) break;
    }
    return first < 0 ? E_FAIL : wr.w->Finalize();
}

// GIF y WebP animados: se montan los cuadros como lo haría un navegador y salen como vídeo, que gasta muchísimo menos.
static HRESULT ConvertAnimation(IWICImagingFactory* f, IWICBitmapDecoder* dec, UINT frames, const std::wstring& tmp, int limit, int W, int H, ProgressFn fn, void* ctx, HANDLE cancel) {
    auto num = [](IWICMetadataQueryReader* q, const wchar_t* k, int def) { PROPVARIANT v; PropVariantInit(&v); if (!q || FAILED(q->GetMetadataByName(k, &v))) return def; int r = v.vt == VT_UI1 ? v.bVal : v.vt == VT_UI2 ? v.uiVal : v.vt == VT_UI4 ? int(v.ulVal) : v.vt == VT_BOOL ? (v.boolVal != 0) : def; PropVariantClear(&v); return r; };
    Com<IWICMetadataQueryReader> g; dec->GetMetadataQueryReader(g.put()); UINT cw = num(g, L"/logscrdesc/Width", 0), ch = num(g, L"/logscrdesc/Height", 0);
    struct Fr { UINT x, y, w, h; int ms, drop; }; std::vector<Fr> fr; int fast = 1000; double total = 0;
    for (UINT i = 0; i < frames; i++) {
        Com<IWICBitmapFrameDecode> b; Com<IWICMetadataQueryReader> q; Fr x{}; MUST(dec->GetFrame(i, b.put())); b->GetSize(&x.w, &x.h); b->GetMetadataQueryReader(q.put());
        x.x = num(q, L"/imgdesc/Left", 0); x.y = num(q, L"/imgdesc/Top", 0); x.drop = num(q, L"/grctlext/Disposal", 0); int cs = num(q, L"/grctlext/Delay", -1); x.ms = cs >= 0 ? cs * 10 : num(q, L"/ANMF/FrameDuration", 100); if (x.ms < 20) x.ms = 100;
        if (!x.w || !x.h || UINT64(x.w) * x.h > 40000000 || x.x > 65535 || x.y > 65535 || total > 600) return E_FAIL;      // tamaños imposibles o una animación de horas
        if (!g || !cw) { cw = std::max(cw, x.x + x.w); ch = std::max(ch, x.y + x.h); } fast = std::min(fast, x.ms); if ((total += x.ms / 1000.) > 600) return E_FAIL; fr.push_back(x);
    }
    if (!cw || !ch || UINT64(cw) * ch > 40000000) return E_FAIL;
    double z = std::min(1.0, std::max(double(W) / cw, double(H) / ch)); UINT ow = std::max(8u, UINT(std::lround(cw * z / 2))) * 2, oh = std::max(8u, UINT(std::lround(ch * z / 2))) * 2; double fps = std::clamp(1000. / fast, 10., double(limit));
    Writer wr; MUST(wr.Open(tmp, ow, oh, fps, nullptr, nullptr));
    std::vector<UINT> canvas(size_t(cw) * ch), saved, px; std::vector<BYTE> small_(size_t(ow) * oh * 4), nv(size_t(ow) * oh * 3 / 2); double end = 0; UINT64 k = 0;
    for (UINT i = 0; i < frames; i++) {
        if (Stopped(cancel)) return E_ABORT;
        auto& x = fr[i]; if (x.drop == 3) saved = canvas;
        Com<IWICBitmapFrameDecode> b; Com<IWICFormatConverter> c; MUST(dec->GetFrame(i, b.put())); MUST(f->CreateFormatConverter(c.put())); MUST(c->Initialize(b, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
        px.resize(size_t(x.w) * x.h); MUST(c->CopyPixels(nullptr, x.w * 4, UINT(px.size() * 4), (BYTE*)px.data()));
        for (UINT j = 0; j < x.h && x.y + j < ch; j++) for (UINT u = 0; u < x.w && x.x + u < cw; u++) {
            UINT s = px[size_t(j) * x.w + u], a = s >> 24; if (!a) continue; auto& o = canvas[size_t(x.y + j) * cw + x.x + u];
            if (a == 255) o = s; else { UINT r = 0; for (int e = 0; e < 32; e += 8) r |= std::min(255u, (s >> e & 255) + (o >> e & 255) * (255 - a) / 255) << e; o = r; }
        }
        Com<IWICBitmap> full; Com<IWICBitmapScaler> sc; MUST(f->CreateBitmapFromMemory(cw, ch, GUID_WICPixelFormat32bppPBGRA, cw * 4, UINT(canvas.size() * 4), (BYTE*)canvas.data(), full.put()));
        MUST(f->CreateBitmapScaler(sc.put())); MUST(sc->Initialize(full, ow, oh, WICBitmapInterpolationModeFant)); MUST(sc->CopyPixels(nullptr, ow * 4, UINT(small_.size()), small_.data()));
        for (UINT y = 0; y < oh; y++) for (UINT u = 0; u < ow; u++) { auto p = &small_[(size_t(y) * ow + u) * 4]; nv[size_t(y) * ow + u] = BYTE(16.5 + (.2126 * p[2] + .7152 * p[1] + .0722 * p[0]) * 219 / 255); }
        for (UINT y = 0; y < oh; y += 2) for (UINT u = 0; u < ow; u += 2) {
            int s[3]{}; for (UINT q : {0u, 4u, ow * 4, ow * 4 + 4}) for (int e = 0; e < 3; e++) s[e] += small_[(size_t(y) * ow + u) * 4 + q + e];
            double R = s[2] / 4., G = s[1] / 4., B = s[0] / 4., Y = .2126 * R + .7152 * G + .0722 * B; auto o = &nv[size_t(ow) * oh + size_t(y / 2) * ow + u]; o[0] = BYTE(128.5 + (B - Y) / 1.8556 * 224 / 255); o[1] = BYTE(128.5 + (R - Y) / 1.5748 * 224 / 255);
        }
        for (end += x.ms / 1000.; k / fps < end - 1e-4; k++) if (Stopped(cancel)) return E_ABORT; else MUST(wr.Put(nv.data(), nv.size(), k / fps));
        if (x.drop == 2) for (UINT j = 0; j < x.h && x.y + j < ch; j++) for (UINT u = 0; u < x.w && x.x + u < cw; u++) canvas[size_t(x.y + j) * cw + x.x + u] = 0;
        if (x.drop == 3) canvas = saved;
        if (fn) fn(std::min(99, int(i * 100 / frames)), ctx);
    }
    return wr.w->Finalize();
}

static ULONGLONG Weight(const std::wstring& p) { WIN32_FILE_ATTRIBUTE_DATA a; return GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a) ? ULONGLONG(a.nFileSizeHigh) << 32 | a.nFileSizeLow : ~0ull; }
static bool SaveJpg(IWICImagingFactory* f, IWICBitmapSource* src, const std::wstring& path, float quality = .95f) {
    Com<IWICStream> s; Com<IWICBitmapEncoder> e; Com<IWICBitmapFrameEncode> fr; Com<IPropertyBag2> bag; Com<IWICFormatConverter> c; WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR; UINT w, h;
    if (FAILED(f->CreateFormatConverter(c.put())) || FAILED(c->Initialize(src, pf, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(c->GetSize(&w, &h)) || FAILED(f->CreateStream(s.put())) || FAILED(s->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) ||
        FAILED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, e.put())) || FAILED(e->Initialize(s, WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(fr.put(), bag.put()))) return false;
    PROPBAG2 o{}; o.pstrName = (LPOLESTR)L"ImageQuality"; VARIANT v; VariantInit(&v); v.vt = VT_R4; v.fltVal = quality; bag->Write(1, &o, &v);
    return SUCCEEDED(fr->Initialize(bag)) && SUCCEEDED(fr->SetSize(w, h)) && SUCCEEDED(fr->SetPixelFormat(&pf)) && SUCCEEDED(fr->WriteSource(c, nullptr)) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit());
}

// Último recurso, si está instalado: FFmpeg, que lee prácticamente todo.
static int WithFfmpeg(const std::wstring& src, const std::wstring& tmp, bool smooth, int limit, int W, int H, ProgressFn fn, void* ctx, HANDLE cancel, double rate) {
    if (GetEnvironmentVariableW(L"FONDO_SIN_FFMPEG", nullptr, 0)) return -1;      // para probar un PC que no lo tiene
    auto ffmpeg = Tool(L"ffmpeg.exe"), ffprobe = Tool(L"ffprobe.exe"); if (ffmpeg.empty() || ffprobe.empty()) return -1;
    std::map<std::string, std::string> v; std::string codec; bool inVideo = false;
    Run(ffprobe, L"-v error -show_entries stream=codec_name,codec_type,pix_fmt,width,height,avg_frame_rate,color_transfer,color_space:"
                 L"stream_side_data=rotation:format=duration -of default=nw=1 -protocol_whitelist file -format_whitelist mov,matroska,avi,flv,asf,mpegts,mpeg,mpegvideo,ogg,mxf,gif,apng,dv,rm,wtv,yuv4mpegpipe,image2,jpegxl_pipe,jpegxl_anim,tiff_pipe,webp_pipe,png_pipe,bmp_pipe,jpeg_pipe -i \"" + src + L"\"", cancel, [&](const std::string& l) {
        auto e = l.find('='); if (e == l.npos) return;
        auto k = l.substr(0, e), x = l.substr(e + 1);
        if (k == "codec_name") { codec = x; inVideo = false; }
        else if (k == "codec_type") { if (x == "video" && !v.count("codec")) { inVideo = true; v["codec"] = codec; } }
        else if (k == "duration") v[k] = x;
        else if (inVideo && !v.count(k)) v[k] = x;
    });
    if (!v.count("codec") || !v.count("width")) return 1;

    double dur = atof(v["duration"].c_str()), num = 0, den = 0;
    sscanf_s(v["avg_frame_rate"].c_str(), "%lf/%lf", &num, &den);
    double fps = den > 0 && num > 0 ? num / den : 30;
    bool hdr = v["color_transfer"] == "smpte2084" || v["color_transfer"] == "arib-std-b67";
    smooth = smooth && dur > 4;

    std::wstring a = L"-hide_banner -nostdin -y -v error -progress pipe:1 -protocol_whitelist file -format_whitelist mov,matroska,avi,flv,asf,mpegts,mpeg,mpegvideo,ogg,mxf,gif,apng,dv,rm,wtv,yuv4mpegpipe,image2,jpegxl_pipe,jpegxl_anim,tiff_pipe,webp_pipe,png_pipe,bmp_pipe,jpeg_pipe -i \"" + src + L"\" -map 0:v:0 -an -sn -dn -map_metadata -1 ";
    double outFps = std::min(fps, double(limit));
    {
        std::wstring f;
        if (hdr) f += L"zscale=t=linear:npl=100,format=gbrpf32le,zscale=p=bt709,tonemap=hable:desat=0,zscale=t=bt709:m=bt709:r=tv,";
        // Los múltiplos exactos (60 -> 30) mantienen el movimiento uniforme.
        if (fps > limit + .5) f += L"fps=" + std::to_wstring(limit) + L",";
        else f += L"fps=" + std::to_wstring(outFps) + L",";
        // Se reduce igual que en Convert, sin recortar: el encuadre se elige después. Las medidas las pone FFmpeg, que ya ha girado los vídeos de móvil.
        auto z = L"*min(1,max(" + std::to_wstring(W) + L"/iw," + std::to_wstring(H) + L"/ih)))'"; f += L"scale=w='round(iw" + z + L":h='round(ih" + z + L":flags=lanczos+accurate_rnd,crop=trunc(iw/2)*2:trunc(ih/2)*2,";
        f += L"scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,setsar=1";
        if (smooth) {      // funde el final con el principio para que el bucle no se note
            wchar_t b[64]; swprintf_s(b, L"%.3f", std::max(0.0, dur - 2.05));
            a += L"-filter_complex \"[0:v:0]" + f + L",split[a][b];[b]trim=0:1,setpts=PTS-STARTPTS[i];[a]trim=start=1,setpts=PTS-STARTPTS[m];"
                 L"[m][i]xfade=transition=fade:duration=1:offset=" + b + L",format=yuv420p[v]\" ";
            auto p = a.find(L"-map 0:v:0 "); a.erase(p, 11); a += L"-map \"[v]\" ";
        } else a += L"-vf \"" + f + L"\" ";
        int g = std::max(30, int(outFps * 2 + .5));
        a += L"-c:v libx264 -preset veryfast -crf 17 -profile:v high -bf 2 -refs 3 -rc-lookahead 25 -threads 6 -g " + std::to_wstring(g) +
             L" -maxrate " + std::to_wstring(rate > 0 ? int(rate) : 20000000) + L" -bufsize " + std::to_wstring(rate > 0 ? int(rate) : 30000000) + L" -flags +cgop -color_primaries bt709 -color_trc bt709 -colorspace bt709 -color_range tv ";
    }
    a += L"-movflags +faststart -f mp4 \"" + tmp + L"\"";
    int last = -1;
    int code = Run(ffmpeg, a, cancel, [&](const std::string& l) {
        if (l.rfind("out_time_us=", 0) || dur <= 0) return;
        int p = std::clamp(int(atof(l.c_str() + 12) / 1e4 / dur), 0, 99);
        if (p != last && fn) fn(last = p, ctx);
    });
    return code;
}

// El sonido se guarda aparte, en AAC: el vídeo no carga con él si no se va a oír. Con bucle suave se funde igual que la imagen.
static HRESULT CopySound(const std::wstring& src, const std::wstring& to, bool smooth, HANDLE cancel, double film = 0, float gain = 1, double stop = 0) {      // film: lo que dura la imagen, si no es lo mismo; gain: por cuánto se multiplica; stop: lo más que puede durar
    const DWORD A = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM; const UINT32 R = 48000; Com<IMFSourceReader> rd; Com<IMFMediaType> pcm, aac; Com<IMFSinkWriter> w; Com<IMFAttributes> at; DWORD st = 0; double dur = 0;
    MUST(MFCreateSourceReaderFromURL(src.c_str(), nullptr, rd.put())); rd->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE); if (FAILED(rd->SetStreamSelection(A, TRUE))) return S_FALSE;
    auto type = [&](Com<IMFMediaType>& t, const GUID& s) { MFCreateMediaType(t.put()); t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio); t->SetGUID(MF_MT_SUBTYPE, s); t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2); t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, R); t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16); };
    type(pcm, MFAudioFormat_PCM); type(aac, MFAudioFormat_AAC); aac->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 20000); MUST(rd->SetCurrentMediaType(A, nullptr, pcm));
    PROPVARIANT pv; PropVariantInit(&pv); if (SUCCEEDED(rd->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &pv))) dur = pv.uhVal.QuadPart / 1e7; if (film > 0) dur = std::min(dur, film); const bool cut = stop > 0 && dur > stop; if (cut) { dur = stop; smooth = true; } const UINT64 end = UINT64(dur * R); smooth = smooth && dur > 4;
    MUST(MFCreateAttributes(at.put(), 1)); at->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4); MUST(MFCreateSinkWriterFromURL(to.c_str(), nullptr, at, w.put())); MUST(w->AddStream(aac, &st)); MUST(rd->GetCurrentMediaType(A, pcm.put())); MUST(w->SetInputMediaType(st, pcm, nullptr)); MUST(w->BeginWriting());
    std::vector<short> head; UINT64 seen = 0, done = 0, tail = UINT64(std::max(0., dur - 1) * R); int peak = 0;
    for (;;) {
        if (Stopped(cancel)) return E_ABORT; if (cut && seen >= end) break; DWORD fl = 0; Com<IMFSample> s; MUST(rd->ReadSample(A, 0, nullptr, &fl, nullptr, s.put())); if (fl & MF_SOURCE_READERF_ERROR) return E_FAIL;
        if (s) {
            Com<IMFMediaBuffer> b, o; BYTE* p; DWORD len; MUST(s->ConvertToContiguousBuffer(b.put())); MUST(b->Lock(&p, nullptr, &len)); std::vector<short> q((short*)p, (short*)p + len / 2); b->Unlock(); size_t from = 0;
            for (size_t i = 0; i + 1 < q.size(); i += 2, seen++) {
                if (cut && seen >= end) { q.resize(i); break; } peak = std::max({peak, std::abs(int(q[i])), std::abs(int(q[i + 1]))}); if (!smooth) continue;
                if (seen < R) { head.push_back(q[i]); head.push_back(q[i + 1]); from = i + 2; }
                else if (seen >= tail && (seen - tail) * 2 + 1 < head.size()) { double k = double(seen - tail) / R; for (int c = 0; c < 2; c++) q[i + c] = short(std::clamp(q[i + c] * std::sqrt(1 - k) + head[(seen - tail) * 2 + c] * std::sqrt(k), -32767., 32767.)); }
            }
            if (gain < 1) for (auto& v : q) v = short(v * gain); DWORD bytes = DWORD((q.size() - from) * 2); if (!bytes) continue; BYTE* d; Com<IMFSample> n; MUST(MFCreateMemoryBuffer(bytes, o.put())); MUST(o->Lock(&d, nullptr, nullptr)); memcpy(d, q.data() + from, bytes); o->Unlock(); o->SetCurrentLength(bytes);
            MUST(MFCreateSample(n.put())); n->AddBuffer(o); n->SetSampleTime(LONGLONG(done * 1e7 / R)); n->SetSampleDuration(LONGLONG(bytes / 4 * 1e7 / R)); MUST(w->WriteSample(st, n)); done += bytes / 4;
        }
        if (fl & MF_SOURCE_READERF_ENDOFSTREAM) break;
    }
    if (!done || peak < 40) return S_FALSE;      // pista muda: no merece la pena
    return w->Finalize();
}
// El de la galería, además, con el volumen a raya: se escucha entero una vez para saber cuánto hay que bajarlo y se vuelve a guardar.
static HRESULT CalmSound(const std::wstring& src, const std::wstring& to) {
    const DWORD A = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM; Com<IMFSourceReader> rd; Com<IMFMediaType> t; auto all = std::make_unique<Loud>(); MUST(MFCreateSourceReaderFromURL(src.c_str(), nullptr, rd.put())); rd->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE); if (FAILED(rd->SetStreamSelection(A, TRUE))) return S_FALSE;
    MUST(MFCreateMediaType(t.put())); t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio); t->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM); t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2); t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000); t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16); MUST(rd->SetCurrentMediaType(A, nullptr, t));
    for (;;) { DWORD fl = 0; Com<IMFSample> s; MUST(rd->ReadSample(A, 0, nullptr, &fl, nullptr, s.put())); if (fl & MF_SOURCE_READERF_ERROR) return E_FAIL; if (s) { Com<IMFMediaBuffer> b; BYTE* p; DWORD len; MUST(s->ConvertToContiguousBuffer(b.put())); MUST(b->Lock(&p, nullptr, &len)); all->Feed((const short*)p, len / 4); b->Unlock(); } if (fl & MF_SOURCE_READERF_ENDOFSTREAM) break; }
    rd.reset(); return CopySound(src, to, false, nullptr, 0, all->Gain(), 500);      // 10 MB de sonido son unos ocho minutos y medio
}
// Busca destellos fuertes en un vídeo: mira la luz de 576 zonas en cada imagen. S_FALSE si los hay.
static HRESULT Blinks(const std::wstring& src) {
    const DWORD V = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM; Com<IMFSourceReader> rd; Com<IMFMediaType> t; UINT32 w = 0, h = 0; auto all = std::make_unique<Flash>(); MUST(MFCreateSourceReaderFromURL(src.c_str(), nullptr, rd.put())); rd->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE); MUST(rd->SetStreamSelection(V, TRUE));
    MUST(MFCreateMediaType(t.put())); t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12); MUST(rd->SetCurrentMediaType(V, nullptr, t)); t.reset(); MUST(rd->GetCurrentMediaType(V, t.put())); MUST(MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h)); if (w < 64 || h < 36) return E_FAIL;
    float curve[256], light[Flash::W * Flash::H]; for (int i = 0; i < 256; i++) curve[i] = float(std::pow(std::clamp((i - 16) / 219., 0., 1.), 2.2));
    for (;;) {
        DWORD fl = 0; LONGLONG at = 0; Com<IMFSample> s; MUST(rd->ReadSample(V, 0, nullptr, &fl, &at, s.put())); if (fl & MF_SOURCE_READERF_ERROR) return E_FAIL; if (fl & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) { t.reset(); MUST(rd->GetCurrentMediaType(V, t.put())); MUST(MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h)); if (w < 64 || h < 36) return E_FAIL; }
        if (s) { Com<IMFMediaBuffer> b; BYTE* p; DWORD len; MUST(s->ConvertToContiguousBuffer(b.put())); MUST(b->Lock(&p, nullptr, &len)); if (len >= size_t(w) * h * 3 / 2) { for (int y = 0; y < Flash::H; y++) for (int x = 0; x < Flash::W; x++) { float v = 0; for (int k = 0; k < 16; k++) v += curve[p[size_t((y * 4 + k / 4 + .5) * h / (Flash::H * 4)) * w + size_t((x * 4 + k % 4 + .5) * w / (Flash::W * 4))]]; light[y * Flash::W + x] = v / 16; } all->Feed(light, at / 1e7); } b->Unlock(); if (all->bad) return S_FALSE; }
        if (fl & MF_SOURCE_READERF_ENDOFSTREAM) return S_OK;
    }
}
static double Length(const std::wstring& file) { Com<IMFSourceReader> rd; PROPVARIANT pv; PropVariantInit(&pv); return SUCCEEDED(MFCreateSourceReaderFromURL(file.c_str(), nullptr, rd.put())) && SUCCEEDED(rd->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &pv)) ? pv.uhVal.QuadPart / 1e7 : 0; }
// ---------- Aparte ----------
// Abrir un vídeo de internet es darle de comer algo desconocido a los códecs de Windows. Se hace en otra copia del programa que no puede poner en marcha
// nada y tiene un tope de memoria (ver Run): si un archivo está hecho para fastidiar, cae ella y la ventana ni se entera. Por su salida dice cómo va.
static bool Calm = false;      // lo que no corre prisa espera a que acabe el juego o vuelva la corriente
static bool Unplugged() { SYSTEM_POWER_STATUS p; return GetSystemPowerStatus(&p) && p.ACLineStatus == 0; }
static HRESULT Apart(const wchar_t* what, const std::wstring& src, const std::wstring& to, bool smooth, ProgressFn fn, void* ctx, HANDLE cancel, int limit = 0, int W = 0, int H = 0, double film = 0, double* said = nullptr) {
    wchar_t o[120]; swprintf_s(o, L"%d,%d,%d,%d,%.3f,%d", smooth ? 1 : 0, limit, W, H, film, Calm ? 1 : 0); HRESULT hr = E_FAIL; if (src.find(L'"') != src.npos || to.find(L'"') != to.npos) return hr;
    int code = Run(ExePath(), std::wstring(L"--aparte ") + what + L" \"" + src + L"\" \"" + to + L"\" " + o, cancel, [&](const std::string& l) { if (!l.compare(0, 3, "hr ")) hr = HRESULT(strtoul(l.c_str() + 3, nullptr, 16)); else if (!l.compare(0, 2, "s ")) { if (said) *said = atof(l.c_str() + 2); } else if (!l.compare(0, 2, "m ")) { if (said) sscanf_s(l.c_str() + 2, "%lf %lf %lf %lf", said, said + 1, said + 2, said + 3); } else if (fn && !l.empty() && l[0] >= '0' && l[0] <= '9') fn(std::clamp(atoi(l.c_str()), 0, 99), ctx); });
    return code == 99 || Stopped(cancel) ? E_ABORT : code ? (FAILED(hr) ? hr : E_FAIL) : hr;
}
static double Seconds(const std::wstring& file) { double s = 0; return Apart(L"duracion", file, L"-", false, nullptr, nullptr, nullptr, 0, 0, 0, 0, &s) == S_OK ? s : 0; }
static void KeepSound(const std::wstring& src, const std::wstring& to, bool smooth, HANDLE cancel) {
    if (Exists(to)) return; HRESULT hr = Apart(L"sonido", src, to, smooth, nullptr, nullptr, cancel); if (hr == S_OK) return; DeleteFileW(to.c_str());
    if (hr == S_FALSE || hr == E_ABORT) return; auto ff = Tool(L"ffmpeg.exe"); if (ff.empty()) return;
    if (Run(ff, L"-hide_banner -nostdin -y -v error " + std::wstring(smooth ? L"-ss 1 " : L"") + L"-protocol_whitelist file -format_whitelist mov,matroska,avi,flv,asf,mpegts,mpeg,mpegvideo,ogg,mxf,gif,apng,dv,rm,wtv,yuv4mpegpipe,image2,jpegxl_pipe,jpegxl_anim,tiff_pipe,webp_pipe,png_pipe,bmp_pipe,jpeg_pipe -i \"" + src + L"\" -map 0:a:0 -vn -map_metadata -1 -c:a aac -b:a 160k \"" + to + L"\"", cancel, [](const std::string&) {})) DeleteFileW(to.c_str());
}

// Tamaño de sobra para la pantalla más grande, o para el conjunto si el fondo se reparte entre todas.
static void Fit(int& W, int& H) {
    W = H = 0; auto m = Monitors(); if (Layout() == LAY_SPAN) { auto a = Bounds(m); W = a.right - a.left; H = a.bottom - a.top; }
    else for (auto& i : m) { W = std::max<int>(W, i.rc.right - i.rc.left); H = std::max<int>(H, i.rc.bottom - i.rc.top); }
    W = std::max(W, 1280) & ~1; H = std::max(H, 720) & ~1;
}
// 0 bien, 99 cancelado, otro valor: ni Windows ni FFmpeg pueden con él.
static int Transcode(const std::wstring& src, const std::wstring& tmp, bool smooth, bool hdr, ProgressFn fn, void* ctx, HANDLE cancel, const Shape* as = nullptr) {      // as: para la galería, con esas medidas y ese peso
    int W, H, limit = TopFps(), code = -1; Fit(W, H); if (as) { W = as->w; H = as->h; limit = std::clamp(limit, 30, 60); } double rate = as ? as->rate : 0;
    if (hdr) { code = WithFfmpeg(src, tmp, smooth, limit, W, H, fn, ctx, cancel, rate); if (!code || code == 99) return code; }      // conserva mejor los colores
    HRESULT hr = Apart(L"video", src, tmp, smooth, fn, ctx, cancel, limit, W, H, rate);
    if (hr == E_ABORT) return 99; if (SUCCEEDED(hr)) return 0;
    Log(L"Windows no pudo convertir %s (0x%08lX)", src.c_str(), hr);
    if (hr == MF_E_END_OF_STREAM || hr == MF_E_INVALID_FILE_FORMAT) return 1;      // dañado: ningún conversor lo va a arreglar
    return hdr ? code : WithFfmpeg(src, tmp, smooth, limit, W, H, fn, ctx, cancel, rate);
}
// La otra punta de Apart: una sola tarea y fuera.
static std::wstring SceneArt(const std::wstring& pkg, const std::wstring& out, HANDLE cancel);
int RunApart(const std::wstring& what, const std::wstring& src, const std::wstring& to, const std::wstring& how) {
    int smooth = 0, limit = 30, W = 0, H = 0, calm = 0; double film = 0; if (swscanf_s(how.c_str(), L"%d,%d,%d,%d,%lf,%d", &smooth, &limit, &W, &H, &film, &calm) != 6) return 1; CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE); if (calm) LowImpact(); Calm = calm != 0;
    auto say = [](const char* t) { DWORD n; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), t, DWORD(strlen(t)), &n, nullptr); }; static auto tell = say; ProgressFn fn = [](int p, void*) { static int was = -1; if (p != was) { was = p; char t[16]; sprintf_s(t, "%d\n", p); tell(t); } while (Calm && (HasGame() || Unplugged())) Sleep(2000); }; HRESULT hr = E_INVALIDARG; char t[40];
    if (what == L"video" || what == L"despacio") {      // «despacio»: solo con el procesador, que escribe siempre igual
        hr = E_FAIL; if (what == L"video") { auto gpu = Gpu(); if (gpu) hr = Convert(src, to, smooth != 0, limit, W, H, gpu, fn, nullptr, nullptr, film); } if (FAILED(hr)) { Log(L"Conversión con la gráfica: 0x%08lX; se prueba con el procesador", hr); hr = Convert(src, to, smooth != 0, limit, W, H, nullptr, fn, nullptr, nullptr, film); }
    } else if (what == L"sonido") hr = CopySound(src, to, smooth != 0, nullptr, film);
    else if (what == L"modelo" || what == L"imagen") hr = OpenAside(what == L"modelo", src, to, W);
    else if (what == L"calma") hr = CalmSound(src, to); else if (what == L"destellos") hr = Blinks(src);
    else if (what == L"medidas") { Com<IMFSourceReader> rd; Com<IMFMediaType> m; UINT32 w = 0, h = 0, n = 0, d = 0; if (SUCCEEDED(hr = MFCreateSourceReaderFromURL(src.c_str(), nullptr, rd.put())) && SUCCEEDED(hr = rd->GetNativeMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, m.put())) && SUCCEEDED(hr = MFGetAttributeSize(m, MF_MT_FRAME_SIZE, &w, &h))) { MFGetAttributeRatio(m, MF_MT_FRAME_RATE, &n, &d); char q[120]; sprintf_s(q, "m %.3f %u %u %.3f\n", Length(src), w, h, d ? double(n) / d : 30); say(q); } }
    else if (what == L"duracion") { sprintf_s(t, "s %.3f\n", Length(src)); say(t); hr = S_OK; }
    else if (what == L"animacion") { Com<IWICImagingFactory> f; Com<IWICBitmapDecoder> d; UINT n = 0; CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put())); if (f && SUCCEEDED(f->CreateDecoderFromFilename(src.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put())) && SUCCEEDED(d->GetFrameCount(&n)) && n) hr = ConvertAnimation(f, d, n, to, limit, W, H, fn, nullptr, nullptr); }
    else if (what == L"escena") hr = SceneArt(src, to, nullptr).empty() ? E_FAIL : S_OK;
    sprintf_s(t, "hr %08lX\n", (unsigned long)hr); say(t); return SUCCEEDED(hr) ? 0 : 1;
}
// YouTube y otras páginas dan el vídeo troceado y con una «lista de edición» de unos milisegundos. Windows no sabe juntar
// las dos cosas y no lee ni una imagen. Sin esa lista se lee entero. Devuelve dónde está; vacío si el archivo no lo necesita.
static std::vector<LONGLONG> EditLists(const std::wstring& file) {
    std::vector<LONGLONG> cuts; HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return cuts;
    auto be = [](const BYTE* p) { return DWORD(p[0]) << 24 | DWORD(p[1]) << 16 | DWORD(p[2]) << 8 | p[3]; }; LONGLONG at = 0; BYTE h[16]; DWORD n; bool pieces = false;
    for (int k = 0; k < 64; k++) {
        LARGE_INTEGER to; to.QuadPart = at; if (!SetFilePointerEx(f, to, nullptr, FILE_BEGIN) || !ReadFile(f, h, 16, &n, nullptr) || n < 8) break; ULONGLONG size = be(h); if (size == 1 && n == 16) size = ULONGLONG(be(h + 8)) << 32 | be(h + 12); if (size < 8 || size > 1ull << 40) break;
        if (memcmp(h + 4, "moov", 4)) { at += LONGLONG(size); continue; }
        if (size > 16 << 20) break; std::vector<BYTE> b((size_t)size); to.QuadPart = at; if (!SetFilePointerEx(f, to, nullptr, FILE_BEGIN) || !ReadFile(f, b.data(), (DWORD)size, &n, nullptr) || n != size) break;
        auto walk = [&](auto& self, size_t from, size_t end, int deep) -> void { for (size_t i = from; i + 8 <= end;) { size_t s = be(&b[i]); if (s < 8 || s > end - i) return; if (!memcmp(&b[i + 4], "mvex", 4)) pieces = true; if (!memcmp(&b[i + 4], "edts", 4)) cuts.push_back(at + LONGLONG(i) + 4); if (!deep && !memcmp(&b[i + 4], "trak", 4)) self(self, i + 8, i + s, 1); i += s; } };
        walk(walk, 8, b.size(), 0); break;
    }
    CloseHandle(f); if (!pieces) cuts.clear(); return cuts;
}
static bool DropEdits(const std::wstring& file, const std::vector<LONGLONG>& cuts) {
    HANDLE f = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false; bool ok = true; DWORD n;
    for (auto c : cuts) { LARGE_INTEGER to; to.QuadPart = c; ok = ok && SetFilePointerEx(f, to, nullptr, FILE_BEGIN) && WriteFile(f, "free", 4, &n, nullptr) && n == 4; } CloseHandle(f); return ok;
}
void MendVideo(const std::wstring& file) { if (auto cuts = EditLists(file); !cuts.empty()) DropEdits(file, cuts); }
// La imagen fija la dibuja el propio reproductor: idéntica al primer fotograma, y de paso comprueba que el vídeo funciona.
static int Poster(const std::wstring& name, HANDLE cancel) { return Run(ExePath(), L"--captura \"video:" + name + L"\" \"" + LibraryDir() + name + L".jpg\"", cancel, [](const std::string&) {}); }

// ---------- Fondos de otros programas ----------
// Wallpaper Engine guarda cada fondo en una carpeta con un project.json; Lively, con un LivelyInfo.json. De ahí solo se leen
// unos pocos datos del primer nivel, y el archivo tiene que estar dentro de esa misma carpeta.
static std::string Small(const std::wstring& p) { std::string s; HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return s; LARGE_INTEGER z{}; DWORD n = 0; if (GetFileSizeEx(f, &z) && z.QuadPart > 0 && z.QuadPart < 4 << 20) { s.resize((size_t)z.QuadPart); if (!ReadFile(f, s.data(), (DWORD)s.size(), &n, nullptr)) n = 0; s.resize(n); } CloseHandle(f); return s; }
static std::wstring Field_(const std::string& t, const char* key) {      // el valor de una clave de primer nivel de un JSON; vacío si no está
    int depth = 0; size_t i = 0; auto word = [&] {      // lee la cadena que empieza en i
        std::string s; for (i++; i < t.size() && t[i] != '"'; i++) { if (t[i] != '\\') { s += t[i]; continue; } if (++i >= t.size()) break; char c = t[i]; if (c == 'u' && i + 4 < t.size()) { wchar_t w = (wchar_t)strtoul(t.substr(i + 1, 4).c_str(), nullptr, 16); i += 4; std::wstring q(1, w); if (w >= 0xD800 && w < 0xDC00 && i + 6 < t.size() && t[i + 1] == '\\' && t[i + 2] == 'u') { q += (wchar_t)strtoul(t.substr(i + 3, 4).c_str(), nullptr, 16); i += 6; } s += Utf8(q); } else s += c == 'n' || c == 't' || c == 'r' ? ' ' : c; }
        i++; return s; };
    while (i < t.size()) {
        char c = t[i]; if (c == '{' || c == '[') depth++; else if (c == '}' || c == ']') depth--; else if (c == '"') {
            auto k = word(); while (i < t.size() && isspace((unsigned char)t[i])) i++; if (i >= t.size() || t[i] != ':') continue; i++; while (i < t.size() && isspace((unsigned char)t[i])) i++; if (depth != 1 || _stricmp(k.c_str(), key) || i >= t.size()) continue;
            if (t[i] == '"') return Wide(word()); auto e = t.find_first_of(",}\r\n", i); return Wide(t.substr(i, e == t.npos ? t.npos : e - i));
        } i++;
    }
    return L"";
}
std::wstring FoundKey(const std::wstring& file) { ULONGLONG h = 14695981039346656037ull; for (auto c : Lower(file)) h = (h ^ c) * 1099511628211ull; wchar_t b[20]; swprintf_s(b, L"%016llx", h); return b; }
std::vector<Found> FindOthers(int& other) {
    std::vector<Found> r; other = 0; if (Trial() && !GetEnvironmentVariableW(L"FONDO_OTROS", nullptr, 0)) return r; auto reg = [](HKEY root, const wchar_t* k, const wchar_t* v) { wchar_t b[1024] = L""; DWORD n = sizeof b; RegGetValueW(root, k, v, RRF_RT_REG_SZ, nullptr, b, &n); std::wstring s = b; for (auto& c : s) if (c == L'/') c = L'\\'; return s; };
    auto folders = [](const std::wstring& d) { std::vector<std::wstring> v; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileExW((d + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); if (h == INVALID_HANDLE_VALUE) return v; do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'.') v.push_back(d + L"\\" + f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); return v; };
    auto look = [&](const std::wstring& dir, const wchar_t* info, const char* file, const char* title, const char* thumb, const wchar_t* from) {
        auto t = Small(dir + L"\\" + info); if (t.empty()) return; auto n = Field_(t, file); bool scene = info[0] == L'p' && Lower(Field_(t, "type")) == L"scene" && Exists(dir + L"\\scene.pkg"); if (scene) n = L"scene.pkg"; for (auto& c : n) if (c == L'/') c = L'\\'; auto d = n.find_last_of(L'.'); auto e = d == n.npos ? L"" : Lower(n.substr(d)); bool ok = false;
        for (auto k : {L".mp4", L".webm", L".mkv", L".avi", L".mov", L".wmv", L".m4v", L".gif", L".jpg", L".jpeg", L".png", L".bmp", L".webp"}) ok |= e == k; if (!ok && !scene) { other++; return; }
        auto inside = [](const std::wstring& s) { return !s.empty() && s.find(L"..") == s.npos && s.find(L':') == s.npos && s[0] != L'\\'; }; Found f; f.from = from; f.scene = scene; bool drive = n.size() > 3 && iswalpha(n[0]) && n[1] == L':' && n[2] == L'\\';      // una ruta entera, solo de Lively y solo de un disco: nunca de otro equipo de la red
        f.file = info[0] == L'L' && Lower(Field_(t, "IsAbsolutePath")) == L"true" ? (drive ? n : L"") : inside(n) ? dir + L"\\" + n : L"";
        WIN32_FILE_ATTRIBUTE_DATA a; if (f.file.empty() || !GetFileAttributesExW(f.file.c_str(), GetFileExInfoStandard, &a) || (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return; f.bytes = (ULONGLONG(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
        f.title = Field_(t, title).substr(0, 80); if (f.title.empty()) f.title = n.substr(n.find_last_of(L'\\') + 1, d); auto p = Field_(t, thumb); for (auto& c : p) if (c == L'/') c = L'\\'; if (inside(p) && Exists(dir + L"\\" + p)) f.thumb = dir + L"\\" + p; for (auto& o : r) if (!_wcsicmp(o.file.c_str(), f.file.c_str())) return; r.push_back(f);
    };
    std::vector<std::wstring> steam; for (auto s : {reg(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"), reg(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath")}) if (!s.empty()) steam.push_back(s);
    if (wchar_t t[512]; GetEnvironmentVariableW(L"FONDO_OTROS", t, 512)) steam = {t};      // para probar con carpetas de mentira
    for (size_t k = 0, n = steam.size(); k < n; k++) { auto t = Small(steam[k] + L"\\steamapps\\libraryfolders.vdf"); for (size_t i = 0; (i = t.find("\"path\"", i)) != t.npos;) { i = t.find('"', i + 6); if (i == t.npos) break; std::string s; for (i++; i < t.size() && t[i] != '"'; i++) if (t[i] != '\\' || (i + 1 < t.size() && t[++i] == '\\')) s += t[i]; steam.push_back(Wide(s)); } }
    std::vector<std::wstring> seen; for (auto& s : steam) { for (auto& c : s) if (c == L'/') c = L'\\'; while (!s.empty() && s.back() == L'\\') s.pop_back(); auto l = Lower(s); if (std::find(seen.begin(), seen.end(), l) != seen.end()) continue; seen.push_back(l); for (auto sub : {L"\\steamapps\\workshop\\content\\431960", L"\\steamapps\\common\\wallpaper_engine\\projects\\myprojects", L"\\steamapps\\common\\wallpaper_engine\\projects\\defaultprojects"}) for (auto& d : folders(s + sub)) look(d, L"project.json", "file", "title", "preview", L"Wallpaper Engine"); }
    std::vector<std::wstring> lively; PWSTR p = nullptr; if (wchar_t t[512]; GetEnvironmentVariableW(L"FONDO_OTROS", t, 512)) lively = {std::wstring(t) + L"\\Lively Wallpaper"}; else if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) { lively = {std::wstring(p) + L"\\Lively Wallpaper", std::wstring(p) + L"\\Packages\\12030rocksdanister.LivelyWallpaper_97hta09mmv6hy\\LocalCache\\Local\\Lively Wallpaper"}; } CoTaskMemFree(p);
    for (size_t k = 0, n = lively.size(); k < n; k++) if (auto d = Field_(Small(lively[k] + L"\\Settings.json"), "WallpaperDir"); !d.empty()) lively.push_back(d);      // si se ha llevado su biblioteca a otra parte
    for (auto& s : lively) for (auto sub : {L"\\Library\\wallpapers", L"\\wallpapers", L"\\Library\\SaveData\\wptmp", L"\\SaveData\\wptmp"}) for (auto& d : folders(s + sub)) look(d, L"LivelyInfo.json", "FileName", "Title", "Thumbnail", L"Lively");
    std::sort(r.begin(), r.end(), [](auto& a, auto& b) { return _wcsicmp(a.title.c_str(), b.title.c_str()) < 0; }); return r;
}

#include "escenas.h"

// La huella de un archivo: su tamaño, su principio y su final. Sobra para saber si ya se añadió, y no hay que leerlo entero.
// Menos los que van sin comprimir: dos imágenes distintas con los mismos bordes coincidirían en todo eso, y la segunda no habría manera de añadirla. Esos, enteros.
static std::wstring Print(const std::wstring& src) {
    HANDLE f = CreateFileW(src.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); LARGE_INTEGER all{}; if (f == INVALID_HANDLE_VALUE) return L""; GetFileSizeEx(f, &all); ULONGLONG h = 14695981039346656037ull ^ ULONGLONG(all.QuadPart); std::vector<BYTE> b(256 << 10); DWORD n = 0;
    auto e = Lower(src.substr(std::min(src.size(), src.find_last_of(L'.')))); bool raw = e == L".bmp" || e == L".tif" || e == L".tiff" || e == L".dds"; while (raw && ReadFile(f, b.data(), DWORD(b.size()), &n, nullptr) && n) for (DWORD i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull;
    for (int k = 0; k < 2 && !raw; k++) { LARGE_INTEGER at{}; at.QuadPart = k ? std::max<LONGLONG>(0, all.QuadPart - LONGLONG(b.size())) : 0; if (SetFilePointerEx(f, at, nullptr, FILE_BEGIN) && ReadFile(f, b.data(), DWORD(b.size()), &n, nullptr)) for (DWORD i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull; } CloseHandle(f); if (!all.QuadPart) return L""; wchar_t t[20]; swprintf_s(t, L"%016llx", h); return t;
}
static std::wstring ImportNew(const std::wstring& src, bool smooth, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error, const std::wstring& title);
std::wstring ImportFile(const std::wstring& src, bool smooth, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error, const std::wstring& title) {
    auto mark = Print(src); if (auto had = mark.empty() ? L"" : CfgIn(L"huellas", mark); !had.empty()) { auto n = had.substr(had.find(L':') + 1); if (had[0] == L'v' ? !VideoPath(n).empty() : IsCreation(had) ? Exists(CreationPath(n)) : Exists(LibraryDir() + n)) { error = L"="; return had; } CfgPut(L"huellas", mark, nullptr); }      // «=»: ya lo tenías, es este
    std::wstring art, name = title; if (src.size() > 4 && Lower(src.substr(src.size() - 4)) == L".pkg") {      // una escena de Wallpaper Engine: de ella se trae su imagen o su vídeo
        CoInitializeEx(nullptr, COINIT_MULTITHREADED); auto root = DataDir() + L"temporal\\", dir = root + L"escena-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) + L"\\"; CreateDirectoryW(root.c_str(), nullptr); CreateDirectoryW(dir.c_str(), nullptr); if (Apart(L"escena", src, dir + L"escena", false, nullptr, nullptr, cancel) == S_OK) art = dir + (Exists(dir + L"escena.mp4") ? L"escena.mp4" : L"escena.jpg"); if (!Exists(art)) art.clear();      // se abre aparte: el archivo viene de internet
        if (art.empty()) { DropTemp(dir + L"x"); error = Stopped(cancel) ? Tr(L"Cancelado.", L"Cancelled.") : Tr(L"De esa escena no se puede sacar ninguna imagen: se dibuja entera dentro de Wallpaper Engine.", L"No picture can be taken from that scene: it is drawn entirely inside Wallpaper Engine."); return L""; }
        if (name.empty()) name = Field_(Small(src.substr(0, src.find_last_of(L'\\') + 1) + L"project.json"), "title").substr(0, 80);
    }
    // De uno en uno en cada biblioteca, también entre procesos: dos archivos distintos que se llaman igual elegirían el mismo nombre libre, y el que fallase se llevaría el del otro.
    auto lock = L"Local\\LightWallpapersImportar" + Lower(LibraryDir()); for (size_t i = 6; i < lock.size(); i++) if (lock[i] == L'\\') lock[i] = L'/'; HANDLE w[2] = {CreateMutexW(nullptr, FALSE, lock.c_str()), cancel};
    bool stop = w[0] && WaitForMultipleObjects(cancel ? 2 : 1, w, FALSE, INFINITE) == WAIT_OBJECT_0 + 1; if (stop) error = Tr(L"Cancelado.", L"Cancelled.");
    auto id = stop ? L"" : ImportNew(art.empty() ? src : art, smooth, fn, ctx, cancel, error, name); if (w[0]) { if (!stop) ReleaseMutex(w[0]); CloseHandle(w[0]); } if (!art.empty()) DropTemp(art); if (!id.empty() && !mark.empty()) CfgPut(L"huellas", mark, id.c_str()); return id;
}
static std::wstring ImportNew(const std::wstring& src, bool smooth, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error, const std::wstring& title) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); CreateDirectoryW(LibraryDir().c_str(), nullptr);
    auto dot = src.find_last_of(L'.'); auto ext = Lower(dot == src.npos ? L"" : src.substr(dot)), name = FreeName(title.empty() ? src : title + L".x"), base = LibraryDir() + name, tmp = base + L".parcial"; auto dir = LibraryDir(); bool full = false;
    auto fail = [&](int code) -> std::wstring {
        ULARGE_INTEGER left{}; if (GetDiskFreeSpaceExW(dir.c_str(), &left, nullptr, nullptr) && left.QuadPart < 2 << 20) full = true;      // se mira antes de borrar lo que quedó a medias
        for (auto& f : {tmp, base + L".jpg", base + L".m4a", base + L".mp4", base + L".ligero.mp4", base + ext}) DeleteFileW(f.c_str());
        error = code == 99 ? Tr(L"Cancelado.", L"Cancelled.") : full ? Tr(L"No cabe en el disco donde se guardan tus fondos. Haz sitio y prueba otra vez.", L"It doesn't fit on the disk where your wallpapers are kept. Free up some space and try again.") : code == -1 ? L"FFMPEG" : Tr(L"Ese archivo no se puede leer. Puede estar dañado.", L"That file can't be read. It may be damaged."); return L"";
    };
    // El mismo archivo en el disco, sin copiarlo: inmediato y sin ocupar nada, aunque luego se borre el original. Si está en otro disco, se copia.
    auto cuts = EditLists(src);
    auto bring = [&](const std::wstring& to) {
        auto at = GetFileAttributesW(src.c_str()); bool fixed = at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_READONLY);      // uno de solo lectura (de una tarjeta, de un disco) no se podría borrar luego de la biblioteca, y su enlace comparte la marca: se copia sin ella
        if (cuts.empty() && !fixed && CreateHardLinkW(to.c_str(), src.c_str(), nullptr)) return true;
        struct Cx { ProgressFn fn; void* ctx; HANDLE cancel; } cx{fn, ctx, cancel};
        bool copied = CopyFileExW(src.c_str(), to.c_str(), [](LARGE_INTEGER all, LARGE_INTEGER got, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID p) -> DWORD {
            auto c = (Cx*)p; if (c->fn && all.QuadPart) c->fn(int(got.QuadPart * 90 / all.QuadPart), c->ctx); return Stopped(c->cancel) ? PROGRESS_CANCEL : PROGRESS_CONTINUE; }, &cx, nullptr, COPY_FILE_FAIL_IF_EXISTS) != 0; if (DWORD why = copied ? 0 : GetLastError(); why == ERROR_DISK_FULL || why == ERROR_HANDLE_DISK_FULL || why == ERROR_FILE_TOO_LARGE) full = true;
        return copied && (!(fixed || !cuts.empty()) || SetFileAttributesW(to.c_str(), FILE_ATTRIBUTE_NORMAL)) && (cuts.empty() || DropEdits(to, cuts));      // el arreglo se hace en la copia, nunca en tu archivo
    };

    // Una creación del editor, propia o de otra persona: se comprueba entera y se guarda ya limpia.
    if (ext == L".crea") {
        Creation c; auto to = CreationPath(name); if (!ReadCreation(src, c) || !SaveCreation(to, c)) return fail(1);
        Run(ExePath(), L"--captura \"creado:" + name + L"\" \"" + PosterPath(L"creado:" + name, 0, 0) + L"\" -1 640 360 0", cancel, [](const std::string&) {}); return L"creado:" + name;
    }
    // Imágenes: todo lo que Windows sepa abrir, fijas o animadas.
    bool picture = false; for (auto e : {L".jpg", L".jpeg", L".jfif", L".png", L".bmp", L".gif", L".webp", L".tif", L".tiff", L".heic", L".heif", L".avif", L".jxl", L".ico", L".dds", L".jxr"}) picture |= ext == e;
    if (picture) {
        Com<IWICImagingFactory> f; Com<IWICBitmapDecoder> d; UINT n = 0; CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put()));
        if (f && SUCCEEDED(f->CreateDecoderFromFilename(src.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put())) && SUCCEEDED(d->GetFrameCount(&n)) && n) {
            if (n > 1 && (ext == L".gif" || ext == L".webp")) {
                int W, H; Fit(W, H); d.reset(); HRESULT hr = Apart(L"animacion", src, tmp, false, fn, ctx, cancel, TopFps(), W, H);
                if (SUCCEEDED(hr) && MoveFileExW(tmp.c_str(), (base + L".mp4").c_str(), 0)) { int c = Poster(name, cancel); if (c == 0 || c > 9 && c < 90) return L"video:" + name; }
                Log(L"Animación %s: 0x%08lX", src.c_str(), hr); return fail(hr == E_ABORT ? 99 : 1);
            }
            { Com<IWICBitmapFrameDecode> one; UINT pw = 0, ph = 0; if (FAILED(d->GetFrame(0, one.put())) || FAILED(one->GetSize(&pw, &ph)) || !pw || !ph || double(pw) * ph > 4e8) return fail(1); } bool native = ext == L".jpg" || ext == L".jpeg" || ext == L".png" || ext == L".bmp"; Com<IWICBitmapFrameDecode> b; auto to = name + (native ? ext : L".jpg");
            // Fotos de móvil guardadas de lado: se enderezan aquí una vez y ya se ven bien en todas partes.
            Com<IWICMetadataQueryReader> q; PROPVARIANT v; PropVariantInit(&v); if (native && ext != L".png" && ext != L".bmp" && SUCCEEDED(d->GetFrame(0, b.put())) && SUCCEEDED(b->GetMetadataQueryReader(q.put())) && SUCCEEDED(q->GetMetadataByName(L"/app1/ifd/{ushort=274}", &v)) && v.vt == VT_UI2 && v.uiVal > 1 && v.uiVal < 9) {
                const int turn[] = {0, 0, WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate180, WICBitmapTransformFlipVertical, WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate90, WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate270};
                Com<IWICBitmap> all; Com<IWICBitmapFlipRotator> r; UINT pw = 0, ph = 0; b->GetSize(&pw, &ph); if (double(pw) * ph <= 2e8 && SUCCEEDED(f->CreateBitmapFromSource(b, WICBitmapCacheOnLoad, all.put())) && SUCCEEDED(f->CreateBitmapFlipRotator(r.put())) && SUCCEEDED(r->Initialize(all, WICBitmapTransformOptions(turn[v.uiVal]))) && SaveJpg(f, r, dir + name + L".jpg")) return L"imagen:" + name + L".jpg";
            }
            if (native ? bring(dir + to) : SUCCEEDED(d->GetFrame(0, b.put())) && SaveJpg(f, b, dir + to)) return L"imagen:" + to;
            Log(L"Imagen que no se pudo guardar: %s", src.c_str()); return fail(Stopped(cancel) ? 99 : 1);
        }
        if (ext != L".gif" && ext != L".webp") {      // HEIC, AVIF o JXL sin su extensión de Windows: los lee FFmpeg, si está. Un HEIC por teselas en un FFmpeg antiguo da solo una, de 512: eso no vale
            auto ff = Tool(L"ffmpeg.exe"), to = base + L".jpg"; if (ff.empty()) return fail(ext == L".heic" || ext == L".heif" || ext == L".avif" || ext == L".jxl" ? -1 : 1); UINT w = 0, h = 0; Com<IWICBitmapFrameDecode> b;
            if (fn) fn(STEP_CONVERT, ctx); bool ok = !Run(ff, L"-hide_banner -nostdin -y -v error -protocol_whitelist file -format_whitelist mov,matroska,avi,flv,asf,mpegts,mpeg,mpegvideo,ogg,mxf,gif,apng,dv,rm,wtv,yuv4mpegpipe,image2,jpegxl_pipe,jpegxl_anim,tiff_pipe,webp_pipe,png_pipe,bmp_pipe,jpeg_pipe -i \"" + src + L"\" -frames:v 1 -map_metadata -1 -q:v 2 -f image2 -update 1 \"" + to + L"\"", cancel, [](const std::string&) {}); if (Stopped(cancel)) return fail(99);
            ok = ok && f && SUCCEEDED(f->CreateDecoderFromFilename(to.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put())) && SUCCEEDED(d->GetFrame(0, b.put())) && SUCCEEDED(b->GetSize(&w, &h)) && !((ext == L".heic" || ext == L".heif") && w == 512 && h == 512); b.reset(); d.reset();
            return ok ? L"imagen:" + name + L".jpg" : fail(1);
        }
    }

    // Vídeo: se prueba tal cual con el propio reproductor.
    bool known = VideoPath(name).empty() && bring(base + ext) && !VideoPath(name).empty(); if (Stopped(cancel)) return fail(99); if (full) return fail(1);
    int code = known ? Poster(name, cancel) : 1, flags = code > 9 && code < 90 ? code - 10 : 0; if (code == 99) return fail(99);
    // Muchos .flv y .mkv llevan dentro un vídeo corriente en un envoltorio que Windows no abre: se cambia el envoltorio, sin volver a comprimir.
    if (auto ff = Tool(L"ffmpeg.exe"); code && !flags && !ff.empty() && (ext == L".flv" || ext == L".f4v" || ext == L".mkv")) {
        if (fn) fn(STEP_CONVERT, ctx); bool ok = !Run(ff, L"-hide_banner -nostdin -y -v error -protocol_whitelist file -format_whitelist mov,matroska,avi,flv,asf,mpegts,mpeg,mpegvideo,ogg,mxf,gif,apng,dv,rm,wtv,yuv4mpegpipe,image2,jpegxl_pipe,jpegxl_anim,tiff_pipe,webp_pipe,png_pipe,bmp_pipe,jpeg_pipe -i \"" + src + L"\" -map 0:v:0 -map 0:a:0? -sn -dn -map_metadata -1 -c:v copy -c:a aac -b:a 160k -movflags +faststart -f mp4 \"" + tmp + L"\"", cancel, [](const std::string&) {}); if (Stopped(cancel)) return fail(99);
        if (ok && MoveFileExW(tmp.c_str(), (base + L".mp4").c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW((base + ext).c_str()); code = Poster(name, cancel); flags = code > 9 && code < 90 ? code - 10 : 0; ext = L".mp4"; known = true; if (code == 99) return fail(99); }
    }
    if (code && !flags || flags & SHOT_CONVERT) {      // no se entiende, está girado o es HDR: hay que convertirlo antes de usarlo
        auto from = known ? base + ext : src; if (fn) fn(STEP_CONVERT, ctx); code = Transcode(from, tmp, smooth, flags & SHOT_CONVERT, fn, ctx, cancel);
        if (code) return fail(code);
        KeepSound(from, base + L".m4a", smooth, cancel);
        // De internet el sonido viene en otro archivo: si la imagen ha perdido su primer segundo en el empalme, él también.
        if (auto song = src.substr(0, src.find_last_of(L'.')) + L".m4a", to = base + L".m4a"; smooth && src.rfind(DataDir() + L"temporal\\", 0) == 0 && !Exists(to) && Exists(song) && Apart(L"sonido", song, to, true, nullptr, nullptr, cancel, 0, 0, 0, Seconds(from)) != S_OK) DeleteFileW(to.c_str());
        if (!MoveFileExW(tmp.c_str(), (base + L".ligero.mp4").c_str(), MOVEFILE_REPLACE_EXISTING)) return fail(1);
        DeleteFileW((base + ext).c_str()); code = Poster(name, cancel); if (code && (code < 10 || code > 90)) { DeleteFileW((base + L".ligero.mp4").c_str()); return fail(code == 99 ? 99 : 1); }
    } else if (flags || smooth) CfgPut(L"pendiente", name, smooth ? L"2" : L"1");
    if (Stopped(cancel)) { CfgPut(L"pendiente", name, nullptr); return fail(99); }
    if (fn) fn(100, ctx);
    return L"video:" + name;
}

// Convierte de uno en uno, con prioridad mínima y sin estorbar a un juego. Si se apaga el PC, sigue la próxima vez.
int RunTune() {
    HANDLE one = CreateMutexW(nullptr, TRUE, L"Local\\LightWallpapersOptimizar"); if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); LowImpact(); SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS); Calm = true;
    // Solo lo que se está usando: con doscientos vídeos recién traídos, convertirlos todos tendría el PC ocupado horas para nada.
    auto next = [] { if (Unplugged()) return std::wstring(); for (auto& n : CfgKeys(L"pendiente")) for (auto& m : Monitors()) if (!_wcsicmp(WallpaperFor(m).c_str(), (L"video:" + n).c_str())) return n; return std::wstring(); };
    for (std::wstring name; !(name = next()).empty();) {
        auto t0 = GetTickCount64();        auto from = VideoPath(name), base = LibraryDir() + name; bool smooth = CfgIn(L"pendiente", name) == L"2"; int code = 1;
        if (!from.empty() && from != base + L".ligero.mp4") {
            code = Transcode(from, base + L".parcial", smooth, false, [](int p, void*) { if (HWND w = FindWindowW(PANEL_CLASS, nullptr)) PostMessageW(w, WMA_TUNED, p, 0); }, nullptr, nullptr);
            if (!code && VideoPath(name).empty()) code = 1;      // lo han quitado mientras tanto
            WIN32_FILE_ATTRIBUTE_DATA a{}, b{}; GetFileAttributesExW(from.c_str(), GetFileExInfoStandard, &a); GetFileAttributesExW((base + L".parcial").c_str(), GetFileExInfoStandard, &b);
            if (!code && b.nFileSizeLow && smooth && Exists(base + L".m4a")) {      // el sonido que vino aparte de internet también pierde su primer segundo, como la imagen
                double len = Seconds(from); auto cut = base + L".sonido.m4a"; if (Apart(L"sonido", base + L".m4a", cut, true, nullptr, nullptr, nullptr, 0, 0, 0, len) == S_OK) { for (int i = 0; i < 20 && !MoveFileExW(cut.c_str(), (base + L".m4a").c_str(), MOVEFILE_REPLACE_EXISTING); i++) Sleep(500); } DeleteFileW(cut.c_str());
            } else if (!code && b.nFileSizeLow) KeepSound(from, base + L".m4a", smooth, nullptr);
            if (!code && b.nFileSizeLow && MoveFileExW((base + L".parcial").c_str(), (base + L".ligero.mp4").c_str(), MOVEFILE_REPLACE_EXISTING)) {
                Log(L"Optimizado en %d ms: %s, de %llu a %llu KB", int(GetTickCount64() - t0), name.c_str(), ((ULONGLONG(a.nFileSizeHigh) << 32) | a.nFileSizeLow) / 1024, ((ULONGLONG(b.nFileSizeHigh) << 32) | b.nFileSizeLow) / 1024);
                // Antes de borrar el original, que puede ser la única copia, el nuevo tiene que abrirse.
                code = Poster(name, nullptr); if (code > 9 && code < 90) code = 0;
                if (code) { DeleteFileW((base + L".ligero.mp4").c_str()); Log(L"«%s» ya optimizado no se abre; se sigue usando el original", name.c_str()); } else if (smooth) DropFitted(name);
                bool used = false; for (auto& m : Monitors()) used |= WallpaperFor(m) == L"video:" + name;
                if (used && !code) { if (smooth) CloseHandle(Launch(L"--aplicar")); else if (HWND h = FindWindowW(HOST_CLASS, nullptr)) SendMessageW(h, WMA_RELOAD, 0, 0); Sleep(3000); }
                for (int i = 0; !code && i < 10 && !DeleteFileW(from.c_str()); i++) Sleep(1000);      // el reproductor anterior tarda un instante en soltarlo
            } else { DeleteFileW((base + L".parcial").c_str()); Log(L"No se pudo optimizar «%s»; se sigue usando tal cual", name.c_str()); }
        }
        if (code && !VideoPath(name).empty()) CfgPut(L"intentados", name, L"1"); CfgPut(L"pendiente", name, nullptr); if (HWND w = FindWindowW(PANEL_CLASS, nullptr)) PostMessageW(w, WMA_TUNED, 101, 0);
    }
    CloseHandle(one); return 0;
}

// Mira si un vídeo tiene destellos fuertes, en otro hilo, mientras se hace lo demás. S_FALSE si los tiene.
struct Eye {
    std::wstring from; HANDLE cancel, run; HRESULT hr = E_FAIL;
    Eye(const std::wstring& f, HANDLE c) : from(f), cancel(c), run(nullptr) { run = CreateThread(nullptr, 0, [](void* p) -> DWORD { auto l = (Eye*)p; l->hr = Apart(L"destellos", l->from, L"-", false, nullptr, nullptr, l->cancel); return 0; }, this, 0, nullptr); }
    HRESULT End() { if (run) { WaitForSingleObject(run, INFINITE); CloseHandle(run); run = nullptr; } return hr; } ~Eye() { End(); } Eye(const Eye&) = delete;
};
// Lo que se publica se vuelve a generar: así no lleva dentro ni ubicación, ni autor, ni ruta, ni nada que no sea la imagen.
bool ExportClean(const std::wstring& id, const std::wstring& base, bool sound, Shared& out, ProgressFn fn, void* ctx, HANDLE cancel) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE); auto name = id.substr(id.find(L':') + 1); bool video = id.rfind(L"video:", 0) == 0; out.kind = video ? L"video" : L"imagen";
    Com<IWICImagingFactory> f; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put())))) return false;
    auto small_ = [&](const std::wstring& from, const std::wstring& to, UINT max, UINT* ow, UINT* oh) {
        Com<IWICBitmapDecoder> d; Com<IWICBitmapFrameDecode> b; Com<IWICFormatConverter> c; Com<IWICBitmapScaler> s; UINT w = 0, h = 0; if (FAILED(f->CreateDecoderFromFilename(from.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put())) || FAILED(d->GetFrame(0, b.put())) || FAILED(b->GetSize(&w, &h)) || !w || !h) return false;
        double z = std::min(1., double(max) / std::max(w, h)); UINT tw = std::max(1u, UINT(w * z + .5)), th = std::max(1u, UINT(h * z + .5)); if (ow) { *ow = tw; *oh = th; }
        return SUCCEEDED(f->CreateFormatConverter(c.put())) && SUCCEEDED(c->Initialize(b, GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) && SUCCEEDED(f->CreateBitmapScaler(s.put())) && SUCCEEDED(s->Initialize(c, tw, th, WICBitmapInterpolationModeFant)) && [&] { for (float q = .95f; q > .5f; q -= .08f) { if (!SaveJpg(f, s, to, q)) return false; if (Weight(to) <= dentro::kPicture) return true; } return false; }();      // el servidor admite 4 MB por imagen: las que tienen mucho detalle se aprietan un poco más
    };
    if (auto p = PosterPath(id, 0, 0); (video || IsCreation(id)) && !Exists(p)) Run(ExePath(), L"--captura \"" + id + L"\" \"" + p + L"\" -1 640 360 0", cancel, [](const std::string&) {});      // recién traído de otro PC: su imagen fija aún no está hecha
    if (IsCreation(id)) {
        Creation c; if (!ReadCreation(CreationPath(name), c) || c.layers[0].style() == 5) return false; out.kind = L"creado";
        // Solo viaja lo que se ve: ni la foto que hubo antes de fondo, ni el nombre de un vídeo que ya no está, ni las imágenes ocultas.
        if (auto& b = c.layers[0]; true) { if (b.style() != 3) b.asset = -1; if (b.style() != 4) b.text.clear(); } for (size_t k = c.layers.size(); k-- > 1;) { auto& l = c.layers[k]; bool under = k + 1 < c.layers.size() && c.layers[k + 1].v[V_CLIP] > .5f; if (l.kind != LY_GROUP && l.kind != LY_WORLD && l.v[V_SHOW] < .5f && !l.keys.count(V_SHOW) && !l.code.count(V_SHOW) && !under && !Scripted(c, k)) c.layers.erase(c.layers.begin() + k); } { Creation used; if (!ParseCreation(PackCreation(c), used)) return false; c = std::move(used); }
        for (auto& a : c.assets) {      // sus imágenes también se rehacen: dentro no puede ir otra cosa
            if (IsMesh(*a)) { Mesh m; if (!ReadMesh(*a, m)) return false; a = std::make_shared<const std::string>(PackMesh(m)); continue; }      // un modelo 3D son solo puntos y triángulos, sin nada más dentro
            auto p = base + L".capa"; DWORD n = 0; HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false; bool ok = WriteFile(h, a->data(), (DWORD)a->size(), &n, nullptr) && n == a->size(); CloseHandle(h);
            a = ok ? CleanImage(p) : nullptr; for (double z = 3072; a && a->size() > dentro::kPicture && z > 400; z *= .8) a = CleanImage(p, z); DeleteFileW(p.c_str()); if (!a) return false;
        }
        out.w = 1920; out.h = 1080;
        return small_(PosterPath(id, 0, 0), base + L".mini.jpg", 480, nullptr, nullptr) && SaveCreation(base + L".crea", c);
    }
    if (!small_(PosterPath(id, 0, 0), base + L".mini.jpg", 480, nullptr, nullptr)) return false;
    if (!video) return small_(PosterPath(id, 0, 0), base + L".jpg", 3840, &out.w, &out.h);
    auto from = VideoPath(name), to = base + L".mp4"; if (from.empty()) return false;
    double m[4]{}; Shape as; if (Apart(L"medidas", from, L"-", false, nullptr, nullptr, cancel, 0, 0, 0, 0, m) != S_OK) return false; if (m[0] > kLongest + .4 || !FitFilm(m[0], m[1], m[2], std::min(m[3], double(std::clamp(TopFps(), 30, 60))), kGive, as)) { out.reason = L"largo"; return false; }      // se sabe antes de hacerle esperar
    Eye eye(from, cancel); int code = Transcode(from, to, false, false, fn, ctx, cancel, &as);      // los destellos se buscan a la vez que se convierte: no se espera más
    if (!code && !KindLooks(to, L"video")) {      // alguna gráfica mete relleno en el vídeo, y eso ni la galería ni este programa lo dan por bueno: se repite sin ella
        Log(L"El vídeo convertido no pasa la revisión; se repite con el procesador"); DeleteFileW(to.c_str()); HRESULT hr = Apart(L"despacio", from, to, false, fn, ctx, cancel, std::clamp(TopFps(), 30, 60), as.w, as.h, as.rate); if (FAILED(hr)) code = 1; else if (!KindLooks(to, L"video")) { Log(L"Tampoco así"); out.reason = L"raro"; eye.End(); return false; }
    }
    if (eye.End() == S_FALSE) { out.reason = L"destellos"; return false; } if (code) return false;      // también el ya aligerado: nada se publica sin volver a generarse
    if (sound) { auto song = base + L".m4a", raw = base + L".voz.m4a"; if (HRESULT hr = Apart(L"calma", SoundPath(name), song, false, nullptr, nullptr, cancel); FAILED(hr)) { DeleteFileW(song.c_str()); KeepSound(SoundPath(name), raw, false, cancel); if (!Exists(raw) || Apart(L"calma", raw, song, false, nullptr, nullptr, cancel) != S_OK) DeleteFileW(song.c_str()); DeleteFileW(raw.c_str()); } else if (hr != S_OK) DeleteFileW(song.c_str()); }
    Com<IMFSourceReader> rd; Com<IMFMediaType> t; PROPVARIANT pv; PropVariantInit(&pv); if (FAILED(MFCreateSourceReaderFromURL(to.c_str(), nullptr, rd.put())) || FAILED(rd->GetNativeMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, t.put()))) return false;
    MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &out.w, &out.h); if (SUCCEEDED(rd->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &pv))) out.seconds = UINT(pv.uhVal.QuadPart / 1e7 + .5); return true;
}

// El sonido se rehace, venga aparte o dentro del propio vídeo.
static bool SafeSound(const std::wstring& film, const std::wstring& song, HANDLE cancel) {
    auto to = song + L".bien.m4a"; for (auto& from : {song, film}) { if (!Exists(from)) continue; HRESULT hr = Apart(L"calma", from, to, false, nullptr, nullptr, cancel); if (hr == S_OK && MoveFileExW(to.c_str(), song.c_str(), MOVEFILE_REPLACE_EXISTING)) return true; DeleteFileW(to.c_str()); if (from != film) { DeleteFileW(song.c_str()); continue; } return hr == S_FALSE; }
    return false;
}
// Un vídeo recién bajado de la galería se mira entero antes de ponerlo, por si quien lo subió usara otro programa: sin destellos fuertes y con el volumen a raya.
int SafeFilm(const std::wstring& film, const std::wstring& song, HANDLE cancel) {
    Eye eye(film, cancel); bool calm = SafeSound(film, song, cancel); HRESULT hr = eye.End(); return hr == S_FALSE ? FILM_FLASH : hr == S_OK && calm ? FILM_GOOD : FILM_BAD;
}

// Para las pruebas: prepara un fondo como si se fuera a subir, sin subirlo, y lo revisa como lo revisaría el servidor. 0 bien, 2 no se pudo, 3 tiene destellos, 4 no pasa la revisión.
int RunClean(const std::wstring& id, const std::wstring& base) {
    Shared s; if (!ExportClean(id, base, true, s, nullptr, nullptr, nullptr)) { Log(L"Copia limpia de %s: no (%s)", id.c_str(), s.reason.c_str()); return s.reason == L"destellos" ? 3 : s.reason == L"raro" ? 4 : 2; }
    auto song = base + L".m4a"; return KindLooks(base + KindTail(s.kind), s.kind) && KindLooks(base + L".mini.jpg", L"imagen") && (!Exists(song) || KindLooks(song, L"sonido")) ? 0 : 4;
}
int RunImport(const std::wstring& what) {
    wchar_t full[2048] = L""; DWORD fn = GetFullPathNameW(what.c_str(), 2048, full, nullptr); std::wstring src = fn && fn < 2048 ? full : what, e; auto t = GetTickCount64();
    auto id = ImportFile(src, CfgInt(L"bucle", 0) != 0, nullptr, nullptr, nullptr, e);
    if (id.empty()) { Log(L"Importar %s: %s", src.c_str(), e.c_str()); return 1; }
    Log(L"Importado en %d ms: %s", int(GetTickCount64() - t), id.c_str());
    return 0;
}


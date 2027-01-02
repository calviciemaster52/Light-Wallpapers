// Sonido del reproductor: escuchar lo que suena en el PC para mover el fondo, y hacer sonar el propio vídeo.
// Escuchar no usa el micrófono: Windows entrega una copia de lo que ya va a los altavoces. No se guarda ni sale de aquí.
#include "common.h"
#include "filtros.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

static struct { SoundLink* s; HANDLE tune[2]; volatile LONG music, strength, sound, volume, yield, always, state, hush; } K;
int SoundState() { return !K.sound || K.volume <= 0 ? 0 : !K.s || K.s->file.empty() ? 1 : K.state; }
void HushSound(bool on) { K.hush = on; PokeSound(); }
void PokeSound() { if (K.tune[1]) SetEvent(K.tune[1]); }      // ha cambiado algo que no puede esperar: se ha tapado, se ve, otro vídeo

void TuneSound() {
    K.music = CfgInt(L"musica", 1); K.strength = std::clamp(CfgInt(L"fuerza", 100), 25, 200); K.sound = CfgInt(L"sonido", 0);
    K.volume = std::clamp(CfgInt(L"volumen", 50), 0, 100); K.yield = CfgInt(L"cede", 1); K.always = CfgInt(L"seguir", 0); for (auto h : K.tune) if (h) SetEvent(h);
}
static bool OutputNow(IMMDeviceEnumerator* en, Com<IMMDevice>& d, std::wstring& id) {      // los altavoces en uso; dice si han cambiado
    Com<IMMDevice> n; LPWSTR s = nullptr; std::wstring now; if (SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, n.put())) && SUCCEEDED(n->GetId(&s))) { now = s; CoTaskMemFree(s); }
    if (now == id) return false; id = now; d = n; return true;
}

// ---------- Escuchar ----------
static const int N = 2048;
#pragma optimize("gt", on)      // lo único que se repite muchas veces por segundo: aquí sí compensa la velocidad
#pragma float_control(precise, off, push)
// Las muestras son números reales: se hace una transformada de la mitad de puntos y se deshace al final. Las tablas se calculan una vez.
struct Spectrum {
    static const int H = N / 2; float ring[N]{}, win[N], x[N], re[H], im[H], c[H], s[H], pw[H]{}, edge[64], share[64], gain[64]; int rev[H], lo[64], hi[64]; size_t at = 0; float top = .02f, made = 0;
    Spectrum() { for (int i = 0; i < N; i++) win[i] = .5f - .5f * std::cos(6.2831853f * i / N); for (int i = 0; i < H; i++) { double a = -6.283185307179586 * i / N; c[i] = float(std::cos(a)); s[i] = float(std::sin(a)); int r = 0; for (int b = 1, v = i; b < H; b <<= 1, v >>= 1) r = r << 1 | (v & 1); rev[i] = r; } }
    void Bands(float rate) {      // repartidas como oye el oído, de 45 Hz a 14 kHz; los agudos traen menos energía: se compensan
        made = rate; for (int b = 0; b < 64; b++) { float l = 45 * std::pow(311.f, b / 64.f) * N / rate, h = 45 * std::pow(311.f, (b + 1) / 64.f) * N / rate; lo[b] = std::min(int(l), H - 2); hi[b] = h - l < 1 ? -1 : std::min(int(h) + 1, H); share[b] = l - int(l); gain[b] = 4.f / N * std::pow(l * rate / N / 100, .55f); }
    }
    void Measure(float rate, float dt, float* v) {
        if (rate != made) Bands(rate); size_t first = N - at; for (size_t i = 0; i < first; i++) x[i] = ring[at + i] * win[i]; for (size_t i = first; i < N; i++) x[i] = ring[i - first] * win[i];
        for (int i = 0; i < H; i++) { int k = rev[i]; re[k] = x[i * 2]; im[k] = x[i * 2 + 1]; }
        for (int i = 0; i < H; i += 4) {      // los dos primeros pasos, sin multiplicar
            float a = re[i] + re[i + 1], b = im[i] + im[i + 1], d = re[i] - re[i + 1], e = im[i] - im[i + 1], f = re[i + 2] + re[i + 3], g = im[i + 2] + im[i + 3], h = re[i + 2] - re[i + 3], q = im[i + 2] - im[i + 3];
            re[i] = a + f; im[i] = b + g; re[i + 2] = a - f; im[i + 2] = b - g; re[i + 1] = d + q; im[i + 1] = e - h; re[i + 3] = d - q; im[i + 3] = e + h;
        }
        float wr[H / 2], wi[H / 2];
        for (int half = 4; half < H; half *= 2) {
            int jump = H / half; for (int k = 0; k < half; k++) { wr[k] = c[k * jump]; wi[k] = s[k * jump]; }
            for (int i = 0; i < H; i += half * 2) { float *ar = re + i, *ai = im + i, *br = ar + half, *bi = ai + half; for (int k = 0; k < half; k++) { float p = br[k] * wr[k] - bi[k] * wi[k], q = br[k] * wi[k] + bi[k] * wr[k]; br[k] = ar[k] - p; bi[k] = ai[k] - q; ar[k] += p; ai[k] += q; } }
        }
        int last = std::min(H - 1, std::max(hi[63], lo[63] + 2)); pw[0] = (re[0] + im[0]) * (re[0] + im[0]);
        for (int k = 1; k <= last; k++) { float ar = (re[k] + re[H - k]) * .5f, ai = (im[k] - im[H - k]) * .5f, br = (im[k] + im[H - k]) * .5f, bi = (re[H - k] - re[k]) * .5f, p = ar + br * c[k] - bi * s[k], q = ai + br * s[k] + bi * c[k]; pw[k] = p * p + q * q; }
        float peak = 0, raw[64];
        for (int b = 0; b < 64; b++) { float m = 0; if (hi[b] < 0) m = std::sqrt(pw[lo[b]]) * (1 - share[b]) + std::sqrt(pw[lo[b] + 1]) * share[b]; else { for (int i = lo[b]; i < hi[b]; i++) m = std::max(m, pw[i]); m = std::sqrt(m); } raw[b] = m * gain[b]; peak = std::max(peak, raw[b]); }
        top = std::max({top * std::exp(-dt / 7), peak, .006f});      // se adapta solo al volumen, sin convertir un susurro en un estruendo
        for (int b = 0; b < 64; b++) v[b] = std::max(0.f, std::pow(raw[b] / top, .8f) - .05f) / .95f;
    }
};
#pragma float_control(pop)
#pragma optimize("", on)
static DWORD WINAPI Ear(void*) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); auto& s = *K.s; auto& h = s.heard; Com<IMMDeviceEnumerator> en; if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(en.put())))) return 0;
    Com<IMMDevice> dev; Com<IAudioMeterInformation> meter; Com<IAudioClient> cl; Com<IAudioCaptureClient> cap; std::wstring id; auto box = std::make_unique<Spectrum>(); auto& sp = *box; float rate = 48000; int ch = 2; ULONGLONG looked = 0, loud = 0, last = GetTickCount64(); float top = 0; LARGE_INTEGER fq, t0, t1; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&t0);
    auto close = [&] { if (cl) cl->Stop(); cap.reset(); cl.reset(); };
    for (;;) {
        bool need = K.music && s.wants; if (!need || WaitForSingleObject(s.seen, 0) != WAIT_OBJECT_0) {      // un vídeo sin nada encima no sigue a la música: ni se escucha
            close(); loud = 0; if (!need) { std::fill(h.band, h.band + 64, 0.f); std::fill(h.mix, h.mix + 4, 0.f); h.show = 0; }
            HANDLE w[] = {s.quit, need ? s.seen : K.tune[0]}; if (WaitForMultipleObjects(2, w, FALSE, INFINITE) == WAIT_OBJECT_0) return 0; last = GetTickCount64(); continue;
        }
        auto now = GetTickCount64();
        if (!looked || now - looked > 3000) { looked = now; if (OutputNow(en, dev, id)) { close(); meter.reset(); if (dev) dev->Activate(__uuidof(IAudioMeterInformation), CLSCTX_ALL, nullptr, (void**)meter.put()); } }
        // Con el PC en silencio no se abre nada: así Windows puede dormir el audio y suspender el equipo con normalidad.
        float peak = cl ? top : 0; top = 0; if (!cl && meter && FAILED(meter->GetPeakValue(&peak))) { id.clear(); looked = 0; meter.reset(); }      // con la escucha abierta, el volumen sale de las propias muestras: preguntarlo cuesta más que calcularlo
        if (peak > .0008f) loud = now; bool want = loud && now - loud < 4000;
        if (want && !cl && dev) {
            WAVEFORMATEX* wf = nullptr; bool ok = SUCCEEDED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)cl.put())) && SUCCEEDED(cl->GetMixFormat(&wf));
            ok = ok && wf->wBitsPerSample == 32 && SUCCEEDED(cl->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 2000000, 0, wf, nullptr)) && SUCCEEDED(cl->GetService(IID_PPV_ARGS(cap.put()))) && SUCCEEDED(cl->Start());
            if (wf) { rate = float(wf->nSamplesPerSec); ch = wf->nChannels; CoTaskMemFree(wf); } if (!ok) { close(); loud = 0; } if (Tracing()) Log(L"música: escuchando (%d)", ok);
        } else if (!want && cl) { close(); if (Tracing()) Log(L"música: silencio, cerrado"); }
        if (cap) for (UINT32 n = 0; SUCCEEDED(cap->GetNextPacketSize(&n)) && n;) {
            BYTE* d; DWORD fl; if (FAILED(cap->GetBuffer(&d, &n, &fl, nullptr, nullptr))) { close(); break; } auto q = (const float*)d; bool mute = fl & AUDCLNT_BUFFERFLAGS_SILENT;
            for (UINT32 i = 0; i < n; i++, sp.at = (sp.at + 1) % N) { float w = mute ? 0 : ch > 1 ? (q[i * ch] + q[i * ch + 1]) * .5f : q[i * ch]; sp.ring[sp.at] = w; top = std::max(top, std::abs(w)); }
            cap->ReleaseBuffer(n);
        }
        QueryPerformanceCounter(&t1); float dt = std::clamp(float(double(t1.QuadPart - t0.QuadPart) / fq.QuadPart), .001f, .2f), v[64]{}; t0 = t1; bool playing = cl && now - loud < 250;
        if (playing) sp.Measure(rate, dt, v); float up = 1 - std::exp(-dt / .022f), down = 1 - std::exp(-dt / .17f), k = K.strength / 100.f;
        for (int b = 0; b < 64; b++) { float t = std::min(1.f, (v[std::max(b - 1, 0)] + 2 * v[b] + v[std::min(b + 1, 63)]) / 4 * k); h.band[b] += (t - h.band[b]) * (t > h.band[b] ? up : down); }
        auto mean = [&](int a, int b) { float m = 0; for (int i = a; i < b; i++) m += h.band[i]; return m / (b - a); }; h.mix[0] = mean(0, 12); h.mix[1] = mean(12, 36); h.mix[2] = mean(36, 64); h.mix[3] = mean(0, 64);
        if (static ULONGLONG said = 0; Tracing() && cl && now - said > 500) { said = now; Log(L"música: banda %d, conjunto %.2f, graves %.2f, presencia %.2f", int(std::max_element(h.band, h.band + 64) - h.band), h.mix[3], h.mix[0], h.show); }
        float goal = loud && now - loud < 1500 ? 1.f : 0.f; h.show += (goal - h.show) * (1 - std::exp(-dt / .35f)); if (h.show < .004f && !goal) h.show = 0;
        HANDLE w[] = {s.quit, K.tune[0]}; if (WaitForMultipleObjects(2, w, FALSE, cl || h.show > 0 ? 32 : 400) == WAIT_OBJECT_0) return 0;
    }
}

// ---------- Sonar ----------
// Windows avisa de que han cambiado los altavoces o de que otro programa empieza a sonar: así no hay que preguntarlo a cada rato.
static struct Bell : IMMNotificationClient, IAudioSessionNotification {
    volatile LONG route = 1, crowd = 1;
    ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall QueryInterface(REFIID id, void** p) override { *p = id == __uuidof(IMMNotificationClient) || id == __uuidof(IUnknown) ? static_cast<IMMNotificationClient*>(this) : id == __uuidof(IAudioSessionNotification) ? (void*)static_cast<IAudioSessionNotification*>(this) : nullptr; return *p ? S_OK : E_NOINTERFACE; }
    HRESULT __stdcall OnDefaultDeviceChanged(EDataFlow f, ERole r, LPCWSTR) override { if (f == eRender && r == eConsole) { InterlockedIncrement(&route); SetEvent(K.tune[1]); } return S_OK; }
    HRESULT __stdcall OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; } HRESULT __stdcall OnDeviceAdded(LPCWSTR) override { return S_OK; } HRESULT __stdcall OnDeviceRemoved(LPCWSTR) override { return S_OK; } HRESULT __stdcall OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
    HRESULT __stdcall OnSessionCreated(IAudioSessionControl*) override { InterlockedIncrement(&crowd); return S_OK; }
} Bells;

// ¿Está sonando otro programa? Se mira sesión por sesión, sin contar la propia, para no quitarse el sonido a uno mismo.
struct Crowd {
    Com<IAudioSessionManager2> m; std::vector<Com<IAudioMeterInformation>> all; LONG seen = 0; ULONGLONG at = 0;
    void Leave() { if (m) m->UnregisterSessionNotification(&Bells); m.reset(); all.clear(); seen = 0; }
    bool Loud(IMMDevice* d) {
        if (!m) { if (!d || FAILED(d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, (void**)m.put()))) return false; m->RegisterSessionNotification(&Bells); }
        if (auto now = GetTickCount64(); seen != Bells.crowd || now - at > 15000) {
            seen = Bells.crowd; at = now; all.clear(); Com<IAudioSessionEnumerator> e; int n = 0; if (FAILED(m->GetSessionEnumerator(e.put()))) return false; e->GetCount(&n);
            for (int i = 0; i < n; i++) { Com<IAudioSessionControl> c; Com<IAudioSessionControl2> c2; Com<IAudioMeterInformation> p; DWORD pid = 0; if (FAILED(e->GetSession(i, c.put())) || (SUCCEEDED(c->QueryInterface(c2.put())) && (c2->IsSystemSoundsSession() == S_OK || (SUCCEEDED(c2->GetProcessId(&pid)) && pid == GetCurrentProcessId()))) || FAILED(c->QueryInterface(p.put()))) continue; all.push_back(p); }
        }
        for (auto& p : all) if (float v = 0; SUCCEEDED(p->GetPeakValue(&v)) && v > .004f) return true; return false;
    }
};

// La pista ya descodificada, a trozos. Una corta se queda entera en memoria (unos 190 KB por segundo) y se suelta el descodificador: repetirla
// es copiar memoria. De una larga solo se guardan el principio, para empalmar el bucle, y lo que está a punto de sonar.
// Un fondo no puede dar un susto: lo que pasa del volumen de una canción normal en internet se baja. Lo flojo no se sube nunca.
static float Tame(const Loud& l) { double db = std::min({0., -14 - l.Whole(), -9 - l.Most()}); return db > -.2 ? 1.f : float(std::pow(10, db / 20)); }

struct Tape {
    static const int B = 16384, KEEP = 45, RING = 10; struct Piece { size_t at = ~size_t(0); std::vector<short> d; };
    Com<IMFSourceReader> rd; UINT rate = 48000; size_t from = 0, next = 0, total = 0; bool fresh = true, ended = false, whole = false, media = false; double secs = 0; std::vector<Piece> all; std::vector<short> nothing = std::vector<short>(B * 2);
    void Close() { rd.reset(); if (std::exchange(media, false)) MFShutdown(); all.clear(); all.shrink_to_fit(); total = next = from = hush = rest = 0; fresh = true; ended = whole = false; secs = 0; loud = {}; soft = goal = 1; }
    bool Open(const std::wstring& file, UINT r) {
        Close(); rate = r; apart = file.size() > 4 && !_wcsicmp(file.c_str() + file.size() - 4, L".m4a"); media = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE)); const DWORD A = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM; Com<IMFMediaType> t; MFCreateMediaType(t.put()); t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio); t->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM); t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2); t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate); t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        if (FAILED(MFCreateSourceReaderFromURL(file.c_str(), nullptr, rd.put())) || FAILED(rd->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE)) || FAILED(rd->SetStreamSelection(A, TRUE)) || FAILED(rd->SetCurrentMediaType(A, nullptr, t))) { Close(); return false; }      // un vídeo sin sonido
        PROPVARIANT v; PropVariantInit(&v); if (SUCCEEDED(rd->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &v))) secs = v.uhVal.QuadPart / 1e7; whole = secs > 0 && secs <= KEEP; if (!whole) all.resize(RING + 1);
        if (whole) { while (!ended && Read()) {} rd.reset(); if (std::exchange(media, false)) MFShutdown(); if (!total) return false; auto faint = [&](size_t i) { auto q = Block(i / B) + i % B * 2; return std::abs(q[0]) < 40 && std::abs(q[1]) < 40; }; for (rest = 0; rest < rate / 16 && rest + 1 < total && faint(total - 1 - rest);) rest++; for (size_t i = 0; i < total; i += B) loud.Feed(Block(i / B), std::min(size_t(B), total - i)); soft = goal = Tame(loud); loud = {}; if (goal < 1 && Tracing()) Log(L"sonido: pista muy alta, se baja a %.2f", goal); } auto d = Block(0); hush = 0; while (hush < rate / 16 && std::abs(d[hush * 2]) < 40 && std::abs(d[hush * 2 + 1]) < 40) hush++; return true;
    }
    Piece& Slot(size_t b) { if (whole) { if (b >= all.size()) all.resize(b + 1); return all[b]; } return all[b ? 1 + b % RING : 0]; }      // el primero siempre a mano
    bool Read() {      // lo siguiente que dé el descodificador, en su sitio según su marca de tiempo
        DWORD fl = 0; LONGLONG ts = 0; Com<IMFSample> s; if (!rd || FAILED(rd->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &fl, &ts, s.put())) || fl & MF_SOURCE_READERF_ERROR) { ended = true; total = std::max(total, next); return false; }
        if (s) {
            Com<IMFMediaBuffer> b; BYTE* p; DWORD len; if (FAILED(s->ConvertToContiguousBuffer(b.put())) || FAILED(b->Lock(&p, nullptr, &len))) return false; size_t n = len / 4, at = size_t(std::max(0., std::round(ts * rate / 1e7))); if (fresh) { from = at < rate / 20u ? 0 : at; fresh = false; next = at; } else if (at > next + rate / 20 && at < next + rate * 5u) next = at; if (whole && next > size_t(rate) * (KEEP + 15)) { b->Unlock(); ended = true; total = all.empty() ? 0 : next; return false; }
            auto q = (const short*)p; for (size_t i = 0; i < n;) { size_t k = next / B, o = next % B, m = std::min(n - i, B - o); auto& c = Slot(k); if (c.at != k) { c.at = k; c.d.assign(B * 2, 0); } memcpy(&c.d[o * 2], q + i * 2, m * 4); i += m; next += m; } b->Unlock(); if (whole && next > size_t(rate) * (KEEP + 15)) { ended = true; total = next; return false; }      // dura mucho más de lo que dice: no se guarda entera
        }
        if (fl & MF_SOURCE_READERF_ENDOFSTREAM) { ended = true; total = next; } return true;
    }
    const short* Block(size_t b) {      // un trozo listo para copiar; silencio si la pista es más corta
        if (whole || (ended && b * B >= total)) return b < all.size() && all[b].at == b ? all[b].d.data() : nothing.data(); auto& c = Slot(b); size_t lo = b * B, hi = lo + B; auto ok = [&] { return c.at == b && from <= lo && (next >= hi || ended); };
        if (ok() || (!b && c.at == 0 && head)) return c.d.data();
        if (fresh || lo < from || lo + size_t(rate) * 3 < next || lo > next + size_t(rate) * 3) { PROPVARIANT v; PropVariantInit(&v); v.vt = VT_I8; v.hVal.QuadPart = LONGLONG(std::max(0., double(lo) / rate - .2) * 1e7); rd->SetCurrentPosition(GUID_NULL, v); fresh = true; ended = false; }
        for (int k = 0; k < 400 && !ok() && !ended; k++) if (!Read()) break; if (!b && ok()) head = true; return c.at == b ? c.d.data() : nothing.data();
    }
    void Calm(short* o, size_t n) {      // una pista corta se mide entera al abrirla y lleva siempre la misma rebaja; de una larga se miran los tres últimos segundos
        for (size_t i = 0; i < n;) {
            size_t m = n - i; if (!whole) { m = std::min(m, size_t(4800 - loud.n)); loud.Feed(o + i * 2, m); if (!loud.n) { if (loud.part.size() > 30) loud.part.erase(loud.part.begin()); goal = Tame(loud); } }
            const float up = 1 + .173f / rate, down = 1 / (.003f * rate); for (size_t e = i + m; i < e; i++) { if (soft == goal) { if (goal == 1) { i = e; break; } } else if (soft > goal) { soft += (goal - soft) * down; if (soft < goal * 1.001f) soft = goal; } else soft = std::min(goal, soft * up); for (int c = 0; c < 2; c++) o[i * 2 + c] = short(o[i * 2 + c] * soft); }      // baja en unas milésimas y vuelve a decibelio y medio por segundo, sin que se note
        }
    }
    Loud loud; float soft = 1, goal = 1; bool head = false, apart = false; size_t hush = 0, rest = 0;      // silencio con el que empieza y acaba: el códec AAC siempre añade unas milésimas, y en el bucle sonarían a microcorte
};

static DWORD WINAPI Voice(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); THREAD_POWER_THROTTLING_STATE eco{THREAD_POWER_THROTTLING_CURRENT_VERSION, THREAD_POWER_THROTTLING_EXECUTION_SPEED, 0}; SetThreadInformation(GetCurrentThread(), ThreadPowerThrottling, &eco, sizeof eco);      // trabaja un instante por segundo, pero a su hora
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); auto& s = *K.s; Com<IMMDeviceEnumerator> en; Com<IMMDevice> dev; std::wstring id, file; LONG route = 0, song = -1; Tape tape; Crowd crowd; if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(en.put())))) return 0; en->RegisterEndpointNotificationCallback(&Bells);
    Com<IAudioClient> cl; Com<IAudioRenderClient> out; Com<IAudioClock> clock; Com<IAudioStreamVolume> level; Com<ISimpleAudioVolume> mixer; UINT32 room = 0; UINT R = 48000; UINT64 hz = 1; float gain = 0; bool running = false, began = false, mute = false, loaded = false, quiet = false; ULONGLONG since = 0, heard = 0, last = 0; int fails = 0, lost = 0; std::vector<short> span;
    LARGE_INTEGER fq; QueryPerformanceFrequency(&fq); auto ticks = [&] { LARGE_INTEGER q; QueryPerformanceCounter(&q); return double(q.QuadPart) / fq.QuadPart; };
    struct Part { UINT64 frame; double pos, step; }; Part parts[8]{}; int used = 0; UINT64 wrote = 0; double pos = 0, bend = 0, drift = 0;      // qué instante del vídeo lleva cada muestra escrita
    // Una copia de prueba hace todo menos oírse.
    auto loud = [&](float v) { gain = v; if (level) { float g = Trial() ? 0 : v * K.volume * K.volume / 1e4f, two[2] = {g, g}; level->SetAllVolumes(2, two); } };
    auto fade = [&](float to, int ms) { float a = gain; int n = std::max(1, ms / 10); if (!cl || a == to) return; for (int i = 1; i <= n; i++) { loud(a + (to - a) * i / n); Sleep(10); } };
    auto stop = [&](int ms) { if (running) { fade(0, ms); cl->Stop(); running = false; } };
    auto close = [&] { stop(30); mixer.reset(); level.reset(); clock.reset(); out.reset(); cl.reset(); room = 0; };
    auto seconds = [&] { return s.length > .2 ? s.length : tape.total ? double(tape.total) / R : std::max(tape.secs, 1.); };
    auto video = [&] { return s.at / 1e7 + (ticks() - double(s.when) / fq.QuadPart) * s.speed; };      // por dónde va la imagen que se está viendo ahora mismo
    auto live = [&] { return ticks() - double(s.when) / fq.QuadPart < .25; };      // al volver a verse, la imagen tarda un instante en echar a andar
    // El bucle: manda el vídeo. Si la pista es más larga se corta ahí; si le falta una pizca se estira, para que no quede un hueco. En el empalme, el principio arranca desde la altura a la que acabó la onda y vuelve a la suya en 5 ms: sin chasquido y sin mover el compás.
    const size_t X = 256; float jump[2]{}; auto fill = [&](UINT32 n) {
        // apart: las versiones anteriores suavizaban el bucle quitando el primer segundo de la imagen, pero no el del sonido bajado aparte; aquí se descuenta
        if (!n) return true; double T = seconds(), na = tape.total ? double(tape.total) / R : tape.secs; size_t lead = tape.apart && na - T > .8 && na - T < 1.35 ? R : size_t(std::clamp((na - T) * R, 0., double(tape.hush))); na -= double(lead) / R; na -= std::clamp((na - T) * R, 0., double(tape.rest)) / R; bool close_ = na < T && T - na <= std::min(.3, T * .012); size_t P = std::max<size_t>(X * 2, size_t(std::llround((close_ ? na : T) * R))); double rate = P / (T * R), step = s.speed * rate * (1 + bend);
        double y = std::fmod(pos, T); if (y < 0) y += T; y *= rate * R; BYTE* d; if (FAILED(out->GetBuffer(n, &d))) return false; auto o = (short*)d; if (std::abs(step - 1) < 1e-5) { step = 1; if (!wrote) { y = std::floor(y); pos = y / (rate * R); } }      // empezando en una muestra entera basta con copiar
        size_t i0 = size_t(y), need = size_t(n * step) + 5; double f = y - double(i0); span.resize(need * 2); i0 = (i0 + P - 1) % P;      // una muestra antes, para interpolar
        for (size_t g = 0, k = i0; g < need;) {
            size_t a = k + lead, b = a / Tape::B, r = a % Tape::B, m = std::min({need - g, size_t(Tape::B) - r, P - k}); memcpy(&span[g * 2], tape.Block(b) + r * 2, m * 4);
            for (size_t q = 0; k + q < X && q < m; q++) { float w = 1 - float(k + q) / X; w *= w; for (int c = 0; c < 2; c++) span[(g + q) * 2 + c] = short(std::clamp(span[(g + q) * 2 + c] + jump[c] * w, -32768.f, 32767.f)); }
            g += m; k += m; if (k >= P) { k = 0; if (g > 1) { auto h = tape.Block(lead / Tape::B) + lead % Tape::B * 2; for (int c = 0; c < 2; c++) jump[c] = 2.f * span[(g - 1) * 2 + c] - span[(g - 2) * 2 + c] - h[c]; } }
        }
        if (step == 1 && f < 1e-4) memcpy(o, &span[2], n * 4); else for (UINT32 i = 0; i < n; i++) { double z = f + i * step; size_t k = size_t(z); float t = float(z - double(k)); auto p = &span[k * 2]; for (int c = 0; c < 2; c++) { float a = p[c], b = p[c + 2], e = p[c + 4], g = p[c + 6], v = b + .5f * t * (e - a + t * (2 * a - 5 * b + 4 * e - g + t * (3 * (b - e) + g - a))); o[i * 2 + c] = short(std::clamp(v, -32768.f, 32767.f)); } }
        tape.Calm(o, n); if (used == 8) { std::copy(parts + 1, parts + 8, parts); used = 7; } parts[used++] = {wrote, pos, s.speed * (1 + bend) / R}; pos += n * s.speed * (1 + bend) / R; wrote += n; return SUCCEEDED(out->ReleaseBuffer(n, 0));
    };
    auto now = [&](double& p) {      // qué instante del vídeo se está oyendo. Con el PC ahogado, Windows contesta con una posición antigua: no vale
        UINT64 a = 0, q = 0; if (FAILED(clock->GetPosition(&a, &q)) || !a) return false; double late = ticks() - q / 1e7; if (late > .12 || late < -.05) return false; double frame = double(a) * R / hz + std::max(late, 0.) * R; for (int i = used; i--;) if (frame >= double(parts[i].frame) || !i) { p = parts[i].pos + (frame - double(parts[i].frame)) * parts[i].step; return true; } return false;
    };
    auto begin = [&] {      // empieza justo donde va la imagen
        cl->Reset(); used = 0; wrote = 0; bend = drift = 0; jump[0] = jump[1] = 0; pos = video() + .043 * s.speed; if (!fill(room)) return false; loud(0); running = SUCCEEDED(cl->Start()); last = GetTickCount64(); return running;
    };
    auto open = [&] {
        WAVEFORMATEX* mix = nullptr; HRESULT hr = dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)cl.put()); if (SUCCEEDED(hr)) hr = cl->GetMixFormat(&mix); UINT r = mix ? std::clamp<UINT>(mix->nSamplesPerSec, 44100, 48000) : 48000; if (mix) CoTaskMemFree(mix); if (r != R) { R = r; loaded = false; }
        // Dos segundos en cola: ni un pico de carga lo corta, y el procesador apenas se despierta. El volumen se cambia aparte, al momento.
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, R, R * 4, 4, 16, 0}; const DWORD how = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY | AUDCLNT_STREAMFLAGS_NOPERSIST;
        for (REFERENCE_TIME len : {20000000, 10000000, 5000000}) if (SUCCEEDED(hr) && !room) { hr = cl->Initialize(AUDCLNT_SHAREMODE_SHARED, how, len, 0, &f, nullptr); if (SUCCEEDED(hr)) { hr = cl->GetBufferSize(&room); break; } cl.reset(); if (SUCCEEDED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)cl.put()))) hr = S_OK; }
        bool ok = SUCCEEDED(hr) && room && SUCCEEDED(hr = cl->GetService(IID_PPV_ARGS(out.put()))) && SUCCEEDED(hr = cl->GetService(IID_PPV_ARGS(clock.put()))) && SUCCEEDED(hr = cl->GetService(IID_PPV_ARGS(level.put()))) && SUCCEEDED(hr = clock->GetFrequency(&hz)); if (!ok && Tracing()) Log(L"sonido: no se abren los altavoces, 0x%08lX", hr);
        if (ok) { cl->GetService(IID_PPV_ARGS(mixer.put())); Com<IAudioSessionControl> c; if (SUCCEEDED(cl->GetService(IID_PPV_ARGS(c.put())))) { c->SetDisplayName(APP_NAME, nullptr); c->SetIconPath((ExePath() + L",-1").c_str(), nullptr); } gain = 0; } else close(); return ok;
    };
    for (;;) {
        if (song != s.song) { stop(120); AcquireSRWLockShared(&s.lock); song = s.song; file = s.file; ReleaseSRWLockShared(&s.lock); tape.Close(); tape.head = false; loaded = false; mute = file.empty(); fails = 0; }
        bool on = !mute && K.sound && K.volume > 0, vis = WaitForSingleObject(s.seen, 0) == WAIT_OBJECT_0 && !s.covered, seen = (vis || (K.always && began)) && s.shown;
        if (!on || !seen) {      // dormido del todo hasta que algo cambie
            stop(120); K.state = mute ? 1 : 3; if (!on) { began = false; close(); crowd.Leave(); tape.Close(); tape.head = false; loaded = false; quiet = false; }
            HANDLE w[] = {s.quit, K.tune[1]}; if (WaitForMultipleObjects(2, w, FALSE, on && vis ? 200 : INFINITE) == WAIT_OBJECT_0) return 0; continue;      // al taparse o verse, quien dibuja avisa con PokeSound
        }
        if (route != Bells.route) { route = Bells.route; if (OutputNow(en, dev, id)) { close(); crowd.Leave(); } }
        if (!dev) { K.state = 7; HANDLE w[] = {s.quit, K.tune[1]}; if (WaitForMultipleObjects(2, w, FALSE, 5000) == WAIT_OBJECT_0) return 0; InterlockedIncrement(&Bells.route); continue; }      // un PC sin altavoces
        if (!cl && !open()) { K.state = 7; if (++fails > 20) fails = 20; HANDLE w[] = {s.quit, K.tune[1]}; if (WaitForMultipleObjects(2, w, FALSE, 250 * fails) == WAIT_OBJECT_0) return 0; id.clear(); InterlockedIncrement(&Bells.route); continue; } fails = 0;
        if (!loaded) { tape.head = false; if (!tape.Open(file, R)) { mute = true; continue; } loaded = true; if (Tracing()) Log(L"sonido: pista de %.2f s para un vídeo de %.2f s, %s", tape.total ? double(tape.total) / R : tape.secs, s.length, tape.whole ? L"en memoria" : L"por trozos"); }
        // Calla enseguida cuando suena otra cosa y vuelve tras unos segundos de silencio, para no ir y venir.
        auto t = GetTickCount64(); if (static ULONGLONG was = 0; Tracing() && std::exchange(was, t) + 1400 < t && running) Log(L"sonido: el hilo llega tarde"); if (K.yield) { bool o = crowd.Loud(dev); if (!o) since = 0; else { if (!since) since = t; heard = t; } quiet = o ? t - since > 400 || quiet : quiet && t - heard < 4000; } else if (quiet || crowd.m) { quiet = false; crowd.Leave(); }
        BOOL hush = FALSE; float knob = 1; if (mixer) { mixer->GetMute(&hush); mixer->GetMasterVolume(&knob); } K.state = K.hush ? 8 : quiet && K.yield != 2 ? 2 : hush || knob < .01f ? 6 : 4;
        float want = quiet ? .25f : 1;      // cede 2: en vez de callar, baja
        if ((quiet && K.yield != 2) || K.hush) { stop(250); HANDLE w[] = {s.quit, K.tune[1]}; if (WaitForMultipleObjects(2, w, FALSE, K.hush ? INFINITE : 500) == WAIT_OBJECT_0) return 0; continue; }
        if (!running && vis && !live()) { HANDLE w[] = {s.quit, K.tune[1]}; if (WaitForMultipleObjects(2, w, FALSE, 15) == WAIT_OBJECT_0) return 0; continue; }
        if (!running) { if (!begin()) { close(); id.clear(); InterlockedIncrement(&Bells.route); continue; } if (Tracing()) Log(L"sonido: suena desde %.2f s", video()); fade(want, 200); began = true; }
        else if (gain != want) fade(want, want < gain ? 300 : 120); else loud(want);      // también aplica al momento un volumen nuevo
        UINT32 pad = 0; if (FAILED(cl->GetCurrentPadding(&pad))) { close(); id.clear(); InterlockedIncrement(&Bells.route); continue; }      // han desenchufado los cascos
        // Pegado a la imagen: una diferencia pequeña se corrige yendo un 0,5 % más rápido o más lento, que no se nota; una grande, volviendo a empezar con un fundido.
        if (double p; vis && live() && now(p)) { double T = seconds(), e = p - video(); e -= T * std::round(e / T); drift += (e - drift) * (t - last < 1500 ? 1. : .35); if (static ULONGLONG said = 0; Tracing() && t - said > 2000) { said = t; Log(L"sonido: %+.0f ms respecto a la imagen, corrige %+.2f %%, cola %u ms", e * 1000, bend * 100, pad * 1000 / R); }
            lost = std::abs(e) > .3 && t - last > 700 ? lost + 1 : 0; if (lost > 1) { if (Tracing()) Log(L"sonido: %+.0f ms de diferencia, se vuelve a enganchar", e * 1000); stop(50); lost = 0; if (begin()) fade(want, 80); continue; } 
            // Si es la imagen la que pierde el paso (la gráfica va cargada), la imagen se salta los que ha perdido o repite uno: no se nota, y el sonido no se toca.
            if (double one = s.frame; one > 0 && !lost && std::abs(drift) > std::max(.02, one * .7) && !s.nudge) { long k = std::clamp(std::lround(drift / one), -1l, 8l); if (!k) k = drift > 0 ? 1 : -1; s.nudge = k; drift -= k * one; }
            bend = std::abs(drift) < .012 ? 0 : std::clamp(-drift * .08, -.003, .003); }
        if (room - pad > room / 3 && !fill(room - pad)) { close(); continue; }
        HANDLE w[] = {s.quit, K.tune[1]}; if (WaitForMultipleObjects(2, w, FALSE, t - last < 3000 || K.yield ? 450 : 900) == WAIT_OBJECT_0) return 0;
    }
}

void WantSound(bool on) { if (!K.s || !!K.s->wants == on) return; K.s->wants = on; if (K.tune[0]) SetEvent(K.tune[0]); }
void StartSound(SoundLink* s) {
    K.s = s; for (auto& h : K.tune) h = CreateEventW(nullptr, FALSE, FALSE, nullptr); TuneSound(); CloseHandle(CreateThread(nullptr, 0, Ear, nullptr, 0, nullptr));
    SetSong(s->file);
}
void SetSong(const std::wstring& file) {
    static bool born = false; auto& s = *K.s; AcquireSRWLockExclusive(&s.lock); s.file = file; InterlockedIncrement(&s.song); ReleaseSRWLockExclusive(&s.lock);
    if (!born && !file.empty()) { born = true; CloseHandle(CreateThread(nullptr, 0, Voice, nullptr, 0, nullptr)); } SetEvent(K.tune[1]);
}

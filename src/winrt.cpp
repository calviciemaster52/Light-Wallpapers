// Lo poco que solo se puede pedir a la parte moderna de Windows: la canción que suena y la imagen de la pantalla de bloqueo.
// La canción: título y artista de los controles multimedia de Windows, los mismos que salen al cambiar el volumen. Solo se lee,
// nada sale del PC. Un hilo lo mira cada dos segundos mientras a la vista haya un texto que lo pida; sin nadie que pregunte, se va.
#include "common.h"
#include <asyncinfo.h>
#include <roapi.h>
#include <windows.media.control.h>
#include <windows.storage.h>
#include <windows.system.userprofile.h>
#include <winstring.h>
#include <algorithm>
#include <type_traits>

namespace wf = ABI::Windows::Foundation; namespace mc = ABI::Windows::Media::Control;
static struct { SRWLOCK lock = SRWLOCK_INIT; std::wstring title, artist; volatile LONG on = 0; volatile LONGLONG asked = 0; } So;
// Estas funciones viven en combase.dll: se piden al usarlas, para que arrancar no cargue con ellas.
static struct { decltype(&RoInitialize) init; decltype(&RoGetActivationFactory) factory; decltype(&WindowsCreateString) make; decltype(&WindowsDeleteString) drop; decltype(&WindowsGetStringRawBuffer) text; } Ro;
static bool Load() {
    HMODULE m = LoadLibraryExW(L"combase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return false; auto get = [m](auto& f, const char* n) { f = (std::remove_reference_t<decltype(f)>)(void*)GetProcAddress(m, n); return f != nullptr; };
    return get(Ro.init, "RoInitialize") && get(Ro.factory, "RoGetActivationFactory") && get(Ro.make, "WindowsCreateString") && get(Ro.drop, "WindowsDeleteString") && get(Ro.text, "WindowsGetStringRawBuffer");
}
static bool Done(IUnknown* op) {      // espera a que Windows conteste, tres segundos como mucho
    Com<IAsyncInfo> i; if (!op || FAILED(op->QueryInterface(IID_PPV_ARGS(i.put())))) return false; AsyncStatus s = AsyncStatus::Started;
    for (int k = 0; k < 150 && SUCCEEDED(i->get_Status(&s)) && s == AsyncStatus::Started; k++) Sleep(20); return s == AsyncStatus::Completed;
}
template <class Op, class T> static bool Await(Op* op, T** out) { return Done(op) && SUCCEEDED(op->GetResults(out)) && *out; }
template <class T> static bool Factory(const wchar_t* cls, Com<T>& out) { HSTRING n = nullptr; if (FAILED(Ro.make(cls, (UINT32)wcslen(cls), &n))) return false; HRESULT hr = Ro.factory(n, IID_PPV_ARGS(out.put())); Ro.drop(n); return SUCCEEDED(hr); }
static std::wstring Take(HSTRING h) { UINT32 n = 0; auto p = Ro.text(h, &n); std::wstring s(p, std::min(n, 200u)); Ro.drop(h); for (auto& c : s) if (c < 32) c = L' '; return s; }
static void Listen() {
    Com<mc::IGlobalSystemMediaTransportControlsSessionManagerStatics> st; Com<mc::IGlobalSystemMediaTransportControlsSessionManager> all;
    if (!Load() || FAILED(Ro.init(RO_INIT_MULTITHREADED)) || !Factory(RuntimeClass_Windows_Media_Control_GlobalSystemMediaTransportControlsSessionManager, st)) return;
    { Com<wf::IAsyncOperation<mc::GlobalSystemMediaTransportControlsSessionManager*>> op; if (FAILED(st->RequestAsync(op.put())) || !Await(op.p, all.put())) return; }
    while (LONGLONG(GetTickCount64()) - So.asked < 5000) {
        std::wstring title, artist; Com<mc::IGlobalSystemMediaTransportControlsSession> one; Com<mc::IGlobalSystemMediaTransportControlsSessionPlaybackInfo> how; auto now = mc::GlobalSystemMediaTransportControlsSessionPlaybackStatus_Closed;
        if (SUCCEEDED(all->GetCurrentSession(one.put())) && one && SUCCEEDED(one->GetPlaybackInfo(how.put())) && how && SUCCEEDED(how->get_PlaybackStatus(&now)) && now == mc::GlobalSystemMediaTransportControlsSessionPlaybackStatus_Playing) {
            Com<wf::IAsyncOperation<mc::GlobalSystemMediaTransportControlsSessionMediaProperties*>> op; Com<mc::IGlobalSystemMediaTransportControlsSessionMediaProperties> p;
            if (SUCCEEDED(one->TryGetMediaPropertiesAsync(op.put())) && Await(op.p, p.put())) { HSTRING h = nullptr; if (SUCCEEDED(p->get_Title(&h))) title = Take(h); h = nullptr; if (SUCCEEDED(p->get_Artist(&h))) artist = Take(h); }
        }
        AcquireSRWLockExclusive(&So.lock); So.title = std::move(title); So.artist = std::move(artist); ReleaseSRWLockExclusive(&So.lock); Sleep(2000);
    }
}
std::wstring Song(bool artist) {
    InterlockedExchange64(&So.asked, GetTickCount64());
    if (!InterlockedExchange(&So.on, 1)) { HANDLE h = CreateThread(nullptr, 0, [](void*) -> DWORD { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); Listen(); Sleep(3000); InterlockedExchange(&So.on, 0); return 0; }, nullptr, 0, nullptr); if (h) CloseHandle(h); else InterlockedExchange(&So.on, 0); }
    AcquireSRWLockShared(&So.lock); auto s = artist ? So.artist : So.title; ReleaseSRWLockShared(&So.lock); return s;
}

bool LockPicture(const std::wstring& file) {      // desde un hilo de trabajo
    namespace ws = ABI::Windows::Storage; namespace up = ABI::Windows::System::UserProfile; if (!Load()) return false; if (HRESULT hr = Ro.init(RO_INIT_MULTITHREADED); FAILED(hr)) return false;
    Com<ws::IStorageFileStatics> files; Com<up::ILockScreenStatics> lock; Com<ws::IStorageFile> f; Com<wf::IAsyncAction> act; HSTRING path = nullptr; if (!Factory(RuntimeClass_Windows_Storage_StorageFile, files) || !Factory(RuntimeClass_Windows_System_UserProfile_LockScreen, lock) || FAILED(Ro.make(file.c_str(), (UINT32)file.size(), &path))) return false;
    Com<wf::IAsyncOperation<ws::StorageFile*>> op; HRESULT hr = files->GetFileFromPathAsync(path, op.put()); Ro.drop(path); if (FAILED(hr) || !Await(op.p, f.put())) return false;
    hr = lock->SetImageFileAsync(f, act.put()); bool ok = SUCCEEDED(hr) && Done(act.p) && SUCCEEDED(act->GetResults()); if (!ok) Log(L"Pantalla de bloqueo: no se ha podido (0x%08lX)", hr); return ok;
}

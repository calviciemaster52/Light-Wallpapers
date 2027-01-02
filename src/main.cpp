#include "common.h"
#include <shellapi.h>
#include <algorithm>
#include <iterator>

// Si el programa se cierra de golpe, deja escrito en registro.txt dónde estaba: con eso, «Avisar de un fallo» ya sirve para arreglarlo. Solo direcciones, ningún dato.
static LONG WINAPI Fell(EXCEPTION_POINTERS* e) {
    static volatile LONG once = 0; if (InterlockedExchange(&once, 1)) return EXCEPTION_EXECUTE_HANDLER; auto base = (ULONG64)GetModuleHandleW(nullptr); wchar_t t[700]; int n = swprintf_s(t, L"cierre inesperado 0x%08lX:", e->ExceptionRecord->ExceptionCode); CONTEXT c = *e->ContextRecord;
    for (int k = 0; k < 24 && c.Rip && n < 660; k++) { HMODULE m = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)c.Rip, &m); n += swprintf_s(t + n, std::size(t) - n, (ULONG64)m == base ? L" %llx" : L" (%llx)", m ? c.Rip - (ULONG64)m : c.Rip); ULONG64 im = 0, frame = 0; void* data = nullptr; auto f = RtlLookupFunctionEntry(c.Rip, &im, nullptr); if (!f) { if (k || !c.Rsp) break; c.Rip = *(ULONG64*)c.Rsp; c.Rsp += 8; continue; } RtlVirtualUnwind(UNW_FLAG_NHANDLER, im, c.Rip, f, &c, &data, &frame, nullptr); }
    Log(L"%s", t); return EXCEPTION_EXECUTE_HANDLER;
}
int APIENTRY wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR, int) {
    HeapSetInformation(nullptr, HeapEnableTerminationOnCorruption, nullptr, 0);
    SetUnhandledExceptionFilter(Fell); SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    PROCESS_MITIGATION_IMAGE_LOAD_POLICY il{}; il.NoRemoteImages = il.NoLowMandatoryLabelImages = il.PreferSystem32Images = 1; SetProcessMitigationPolicy(ProcessImageLoadPolicy, &il, sizeof il);      // nunca se carga código desde la red ni desde carpetas de baja confianza
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    int n = 0;
    LPWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n);
    std::wstring m = n > 1 ? a[1] : L"", p1 = n > 2 ? a[2] : L"", p2 = n > 3 ? a[3] : L"", p3 = n > 4 ? a[4] : L"-1", p4 = n > 5 ? a[5] : L"0", p5 = n > 6 ? a[6] : L"0", p6 = n > 7 ? a[7] : L"0";
    LocalFree(a);

    if (m == L"--reproductor") return RunPlayer(hi, (HWND)(ULONG_PTR)_wcstoui64(p1.c_str(), nullptr, 10));
    if (m == L"--instalar") {      // sin preguntar nada: para quien instala desde la consola
        bool on = FindWindowW(HOST_CLASS, nullptr) != nullptr; if (!Install(true, true, true)) return 1; if (!on && p1 != L"abrir") return 0;
        auto exe = InstallDir() + L"LightWallpapers.exe", cmd = L"\"" + exe + (p1 == L"abrir" ? L"\" --actualizado" : L"\" --silencio"); STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{}; if (CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, InstallDir().c_str(), &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } return 0;      // se ha cerrado para relevarlo: sin esto el fondo se quedaría parado hasta reiniciar
    }
    if (m == L"--instalado")   return RunInstalled(p1);
    if (m == L"--clic-derecho") { SetContextMenu(p1 != L"no"); return 0; }
    if (m == L"--desinstalar") return RunUninstall(p1 == L"callado");
    if (m == L"--panel")       return RunPanel(hi, p1);
    if (m == L"--creador")     return RunCreator(hi, p1);
    if (m == L"--captura")     return RunShot(p1, p2, _wtof(p3.c_str()), _wtoi(p4.c_str()), _wtoi(p5.c_str()), _wtoi(p6.c_str()));
    if (m == L"--video")       return RunFilm(p1, p2, _wtof(p3.c_str()), _wtoi(p4.c_str()), _wtoi(p5.c_str()), _wtoi(p6.c_str()));
    if (m == L"--medir")       return RunBench(p1, std::clamp(_wtoi(p2.c_str()) > 15 ? _wtoi(p2.c_str()) : 1920, 16, 7680), std::clamp(_wtoi(p3.c_str()) > 15 ? _wtoi(p3.c_str()) : 1080, 16, 4320));
    if (m == L"--importar")    return RunImport(p1);
    if (m == L"--aparte")      return RunApart(p1, p2, p3, p4);
    if (m == L"--limpia")      return RunClean(p1, p2);
    if (m == L"--optimizar")   return RunTune();
    if (m == L"--cotejar")     return RunCheck(p1);
    if (m == L"--aplicar")     return RunApply(!p1.empty());
    if (m == L"--siguiente")   return RunNext();
    if (m == L"--anterior")    return RunBack();
    if (m == L"--poner") {      // por su identificador o por su título: para Stream Deck, AutoHotkey, tareas programadas...
        for (auto& i : Library()) if (!_wcsicmp(i.id.c_str(), p1.c_str()) || !_wcsicmp(i.title.c_str(), p1.c_str())) { Remember(CfgGet(L"actual", L"")); CfgSet(L"actual", i.id); if (Layout() == LAY_EACH) for (auto& k : Monitors()) CfgSet((L"pantalla_" + k.key).c_str(), i.id); CfgSet(L"rotado", std::to_wstring(Minutes())); return RunApply(false); } return 1; }
    if (m == L"--sonido" || m == L"--volumen") { if (m == L"--volumen") PutVolume(_wtoi(p1.c_str())); else PutSound(p1.empty() ? !SoundOn() : p1 != L"no"); if (HWND h = FindWindowW(HOST_CLASS, nullptr)) PostMessageW(h, WMA_TUNE, 0, 0); return 0; }
    if (m == L"--firma")      return RunSigned(p1, p2, p3, p4);
    if (m == L"--mirar")       return LookNew(true);
    if (m == L"--arranque")    return RunFix();
    if (m.size() > 1 && (m[0] == L'/' || m[0] == L'-') && (m[1] | 32) == L's' && (m.size() == 2 || m[2] == L':')) return RunSaver(hi);      // así llama Windows a un salvapantallas
    if (m.size() > 1 && m[0] == L'/' && ((m[1] | 32) == L'p')) return 0;

    HWND host = FindWindowW(HOST_CLASS, nullptr);
    if (m == L"--salir") { if (host) PostMessageW(host, WM_CLOSE, 0, 0); return 0; }
    if (m == L"--pausa") { if (host) PostMessageW(host, WMA_TOGGLE, 0, 0); return 0; }
    if (m == L"--actualizado") {      // recién puesta la versión nueva: se releva a la anterior
        if (host) { DWORD pid = 0; GetWindowThreadProcessId(host, &pid); HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid); PostMessageW(host, WM_CLOSE, 0, 0); if (h) { WaitForSingleObject(h, 8000); CloseHandle(h); } host = nullptr; }
        for (int k = 0; k < 150; k++) { HWND w = OpenWindow_(PANEL_CLASS); if (!w) break; if (!(k % 50)) PostMessageW(w, WM_CLOSE, 0, 0); Sleep(20); }      // y a su ventana, que si no se quedaría ella
        if (CfgGet(L"actual", L"").empty()) RememberOriginal(); NoteVersion(); bool up = false; if (HANDLE h = Launch(L"--silencio")) { WaitForInputIdle(h, 3000); up = p1 != L"callado" || WaitForSingleObject(h, 4000) == WAIT_TIMEOUT; CloseHandle(h); } if (p1 == L"callado") return !up; return RunPanel(hi, L"");
    }
    // El Explorador arranca el programa en la carpeta del archivo: quedarse en ella impediría borrarla, o expulsar el USB, hasta apagar el PC.
    auto leave = [] { wchar_t d[MAX_PATH]; if (GetSystemDirectoryW(d, MAX_PATH)) SetCurrentDirectoryW(d); };
    if (m == L"--silencio") { leave(); return host ? 0 : RunHost(hi); }
    // La ventana la abre este mismo proceso, sin pasar por el vigilante: es lo más rápido. Puede traer un archivo desde el menú del
    // Explorador, o soltado encima del programa. Si ya está abierta, RunPanel se la enseña y termina.
    auto file = m == L"--anadir" ? p1 : m; if (file.empty() || file.rfind(L"--", 0) == 0 || !(Exists(file) || IsLink(file))) file.clear();
    if (!file.empty() && !IsLink(file)) { std::wstring whole(32768, 0); DWORD k = GetFullPathNameW(file.c_str(), 32768, whole.data(), nullptr); if (k && k < 32768) { whole.resize(k); file = whole; } } leave();      // la ruta puede venir a medias, y quizá la abra otro proceso
    if (file.empty() && CanInstall() && !CfgInt(L"sin_instalar", 0)) { if (HWND w = FindWindowW(PANEL_CLASS, nullptr)) { PostMessageW(w, WM_CLOSE, 0, 0); for (int k = 0; k < 40 && IsWindow(w); k++) Sleep(50); } return RunPanel(hi, L"", true); }      // recién descargado: lo primero es ofrecer instalarlo
    if (!host) { if (CfgGet(L"actual", L"").empty()) RememberOriginal(); if (HANDLE h = Launch(L"--silencio")) CloseHandle(h); }      // el primer día, antes de tocar nada
    return RunPanel(hi, file);
}

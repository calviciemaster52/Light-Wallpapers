// Copia de seguridad, traslado a otro PC y diagnóstico. Es parte de panel.cpp.
// La copia es una carpeta con el programa, los ajustes y los fondos: abierta desde un USB ya funciona sola, porque lleva su config.ini al lado.
static std::wstring PickFolder(const wchar_t* title) {
    if (wchar_t t[512]; Trial() && GetEnvironmentVariableW(L"FONDO_CARPETA", t, 512)) return t;      // para las pruebas, sin la ventana de elegir
    Com<IFileOpenDialog> d; Com<IShellItem> s; LPWSTR w = nullptr; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(d.put())))) return L""; d->SetTitle(title); d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);      // sin lo último, la ventana se quedaría en esa carpeta y el USB no se dejaría expulsar
    if (FAILED(d->Show(P.wnd)) || FAILED(d->GetResult(s.put())) || FAILED(s->GetDisplayName(SIGDN_FILESYSPATH, &w))) return L""; std::wstring r = w; CoTaskMemFree(w); while (!r.empty() && r.back() == L'\\') r.pop_back(); return r;
}
struct Haul { std::vector<std::pair<std::wstring, std::wstring>> files; std::vector<std::wstring> dirs; std::wstring from, to; ULONGLONG all = 0, done = 0; int lost = 0, had = 0, other = 0; std::map<std::wstring, std::wstring> moved; bool full = false, settings = false, ok = false; Task* task = nullptr; };
// Los archivos de una biblioteca: sin lo que quedó a medias ni las imágenes fijas que el programa rehace solo.
static std::wstring Stem(std::wstring s) { CharLowerBuffW(s.data(), (DWORD)s.size()); s = s.substr(0, s.find_last_of(L'.')); if (s.size() > 7 && !s.compare(s.size() - 7, 7, L".ligero")) s.resize(s.size() - 7); return s; }
static void Shelve(Haul& h, const std::wstring& from, const std::wstring& to, bool known) {      // known: solo lo que el programa sabe abrir
    WIN32_FIND_DATAW f; HANDLE k = FindFirstFileW((from + L"*").c_str(), &f); if (k == INVALID_HANDLE_VALUE) return;
    do { std::wstring s = f.cFileName; auto ends = [&](const wchar_t* e) { size_t n = wcslen(e); return s.size() > n && !_wcsicmp(s.c_str() + s.size() - n, e); }; if ((f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) || ends(L".parcial") || !s.rfind(L"_original", 0) || (s[0] == L'_' && s.rfind(L"_p_", 0) && ends(L".jpg"))) continue;
        if (known) { auto d = s.find_last_of(L'.'); auto e = L"*" + (d == s.npos ? std::wstring(L"?") : s.substr(d)) + L";"; CharLowerBuffW(e.data(), (DWORD)e.size()); if ((std::wstring(kTypes) + L";*.m4a;").find(e) == std::wstring::npos || s.find_first_of(L"\\/:\"") != s.npos) continue; } h.files.push_back({from + s, to + s}); h.all += ULONGLONG(f.nFileSizeHigh) << 32 | f.nFileSizeLow; } while (FindNextFileW(k, &f)); FindClose(k);
}
static DWORD CALLBACK Hauled(LARGE_INTEGER, LARGE_INTEGER now, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID p) { auto& h = *(Haul*)p; if (WaitForSingleObject(h.task->stop, 0) == WAIT_OBJECT_0) return PROGRESS_CANCEL; Report(int((h.done + now.QuadPart) * 99 / std::max<ULONGLONG>(1, h.all)), h.task); return PROGRESS_CONTINUE; }
static bool Halt(Task* t) { return WaitForSingleObject(t->stop, 0) == WAIT_OBJECT_0; }
static bool Settle(const std::wstring& a, const std::wstring& b) {      // pone el nombre definitivo, sin pisar nunca lo que haya. Un antivirus puede tenerlo cogido justo después de copiarlo
    for (int k = 0;; k++) { if (MoveFileExW(a.c_str(), b.c_str(), 0)) return true; auto why = GetLastError(); if (k == 40 || (why != ERROR_ACCESS_DENIED && why != ERROR_SHARING_VIOLATION) || Exists(b)) { SetLastError(why); return false; } Sleep(200); }
}
// Cada archivo lleva otro nombre hasta que está entero: si se va la luz o se saca el USB, no queda uno a medias que parezca bueno. Falso si se ha cancelado, y entonces no deja nada de lo que había traído.
static bool Carry(Haul& h, Task* t) {
    h.task = t; ULARGE_INTEGER room{}; if (GetDiskFreeSpaceExW(h.to.c_str(), &room, nullptr, nullptr) && room.QuadPart < h.all + (64 << 20)) { h.full = true; return true; } for (auto& d : h.dirs) CreateDirectoryW(d.c_str(), nullptr);
    std::vector<std::wstring> made; for (auto& [a, b] : h.files) {
        if (Halt(t)) break; WIN32_FILE_ATTRIBUTE_DATA i{}; GetFileAttributesExW(a.c_str(), GetFileExInfoStandard, &i); auto half = b + L".parcial";
        if (CopyFileExW(a.c_str(), half.c_str(), Hauled, &h, nullptr, 0) && Settle(half, b)) made.push_back(b); else { auto why = GetLastError(); DeleteFileW(half.c_str()); if (Halt(t)) break; h.lost++; Log(L"Copia: no se pudo con %s (%lu)", b.c_str(), why); }
        h.done += ULONGLONG(i.nFileSizeHigh) << 32 | i.nFileSizeLow;
    }
    if (!Halt(t)) return true; for (auto& f : made) DeleteFileW(f.c_str()); return false;
}
// La copia se hace en una carpeta aparte que solo toma su nombre al final. Esto quita lo que quedara en ella.
static void Scrap(const std::wstring& dir) {
    for (auto& d : {dir + L"\\fondos", dir}) { auto at = GetFileAttributesW(d.c_str()); if (at == INVALID_FILE_ATTRIBUTES || (at & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        WIN32_FIND_DATAW f; if (HANDLE k = FindFirstFileW((d + L"\\*").c_str(), &f); k != INVALID_HANDLE_VALUE) { do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW((d + L"\\" + f.cFileName).c_str()); while (FindNextFileW(k, &f)); FindClose(k); } RemoveDirectoryW(d.c_str()); }
}
// A qué fondo acompaña un archivo de la biblioteca: el suyo o, si es un retoque o una miniatura, el de su fondo. Ese nombre está en s desde «at».
static std::wstring Whose(const std::wstring& s, size_t& at) {
    auto n = Stem(s); at = 0; for (auto p : {L"_p_", L"_r_video_", L"_r_creado_"}) if (!n.rfind(p, 0)) { at = wcslen(p); return n.substr(at); } if (!n.rfind(L"_r_imagen_", 0)) { at = 10; return Stem(n.substr(at)); } return n;
}
// ¿Son el mismo? Hasta 64 MB se miran enteros; de uno mayor, dieciséis trozos repartidos: leer dos veces una biblioteca entera desde un USB llevaría minutos.
static bool Twin(const std::wstring& a, const std::wstring& b, Task* t) {
    HANDLE f[2]; LARGE_INTEGER z[2]{}; for (int k = 0; k < 2; k++) f[k] = CreateFileW((k ? b : a).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); bool ok = true; for (int k = 0; k < 2; k++) ok = ok && f[k] != INVALID_HANDLE_VALUE && GetFileSizeEx(f[k], &z[k]); ok = ok && z[0].QuadPart == z[1].QuadPart;
    const DWORD part = 1 << 20; std::vector<char> x(part), y(part); LONGLONG all = z[0].QuadPart, step = all > 64 << 20 ? (all - part) / 15 : part; for (LONGLONG at = 0; ok && at < all && !Halt(t); at += step) { LARGE_INTEGER p; p.QuadPart = at; DWORD n = 0, m = 0; ok = SetFilePointerEx(f[0], p, nullptr, FILE_BEGIN) && SetFilePointerEx(f[1], p, nullptr, FILE_BEGIN) && ReadFile(f[0], x.data(), part, &n, nullptr) && ReadFile(f[1], y.data(), part, &m, nullptr) && n && n == m && !memcmp(x.data(), y.data(), n); }
    for (auto h : f) if (h != INVALID_HANDLE_VALUE) CloseHandle(h); return ok;
}
// Al recuperar, lo que ya está aquí no se toca. Si con ese nombre hay otra cosa distinta, sea del tipo que sea, lo de la copia se trae con otro nombre y con todo lo suyo.
static void Meet(Haul& h, const std::wstring& to, const std::vector<std::pair<std::wstring, std::wstring>>& marks, Task* t) {
    using Names = std::map<std::wstring, std::vector<std::wstring>>; Names here, there; size_t at; auto last = [](const std::wstring& p) { return p.substr(p.find_last_of(L'\\') + 1); }; auto low = [](std::wstring s) { CharLowerBuffW(s.data(), (DWORD)s.size()); return s; };
    WIN32_FIND_DATAW f; if (HANDLE k = FindFirstFileW((to + L"*").c_str(), &f); k != INVALID_HANDLE_VALUE) { do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) here[Whose(f.cFileName, at)].push_back(f.cFileName); while (FindNextFileW(k, &f)); FindClose(k); } for (auto& [a, b] : h.files) there[Whose(last(a), at)].push_back(last(a));
    auto ends = [&](const std::wstring& s, const wchar_t* e) { size_t n = wcslen(e); return s.size() > n && low(s.substr(s.size() - n)) == e; }; auto mains = [&](const std::vector<std::wstring>& all) { std::vector<std::wstring> r, jpg; for (auto& s : all) if (s[0] != L'_' && !ends(s, L".m4a")) (ends(s, L".jpg") ? jpg : r).push_back(s); return r.empty() ? jpg : r; };      // el .jpg de un vídeo es su miniatura, que puede salir distinta
    std::map<std::wstring, int> same; for (auto& [k, v] : marks) if (!v.rfind(L"video:", 0) && !_wcsicmp(CfgIn(L"huellas", k).c_str(), v.c_str())) same[low(v.substr(6))] = 1;      // los dos salieron del mismo archivo
    auto from = h.files.empty() ? L"" : h.files[0].first.substr(0, h.files[0].first.find_last_of(L'\\') + 1); std::map<std::wstring, int> drop;
    for (auto& [k, all] : there) {
        if (here.find(k) == here.end()) continue; auto a = mains(all); bool thin = false; auto twin = [&](const std::wstring& name) { for (auto& x : a) for (auto& y : mains(here[name])) { if (name == k) thin |= ends(x, L".ligero.mp4") || ends(y, L".ligero.mp4"); if (name + low(x.substr(k.size())) == low(y) && Twin(from + x, to + y, t)) return true; } return false; };
        if (a.empty() || twin(k) || (thin && same.count(k))) { drop[k] = 1; continue; }      // optimizar un vídeo lo cambia, pero sigue siendo el mismo
        for (int n = 2;; n++) { auto tail = L" " + std::to_wstring(n); if (Halt(t)) return; if (here.count(k + tail) ? !twin(k + tail) : there.count(k + tail) != 0) continue; h.moved[k] = a[0].substr(0, k.size()) + tail; if (here.count(k + tail)) drop[k] = 1; else h.other++; break; }      // puede que ya viniera con ese nombre otra vez
    }
    std::vector<std::pair<std::wstring, std::wstring>> v; h.all = 0; for (auto& [a, b] : h.files) { auto s = last(a), k = Whose(s, at); if (drop.count(k)) { h.had++; continue; } if (auto m = h.moved.find(k); m != h.moved.end()) s.replace(at, k.size(), m->second); v.push_back({a, to + s}); WIN32_FILE_ATTRIBUTE_DATA i{}; GetFileAttributesExW(a.c_str(), GetFileExInfoStandard, &i); h.all += ULONGLONG(i.nFileSizeHigh) << 32 | i.nFileSizeLow; } h.files = std::move(v);
}
static std::wstring Renamed(const Haul& h, const std::wstring& id) {      // cómo se llama ahora aquí un fondo de la copia
    auto c = id.find(L':'); auto kind = id.substr(0, c); if (c == id.npos || (kind != L"video" && kind != L"imagen" && kind != L"creado")) return id; auto k = kind == L"imagen" ? Stem(id.substr(c + 1)) : id.substr(c + 1); CharLowerBuffW(k.data(), (DWORD)k.size()); auto m = h.moved.find(k); return m == h.moved.end() ? id : id.substr(0, c + 1) + m->second + id.substr(c + 1 + k.size());
}
static std::wstring Left_(const Haul& h) { return h.lost ? std::to_wstring(h.lost) + Tr(L" archivos no se pudieron copiar: están en registro.txt.", L" files could not be copied: see registro.txt.") : L""; }
static void Backup() {
    auto d = PickFolder(Tr(L"Dónde guardar la copia (un USB, otro disco…)", L"Where to save the copy (a USB stick, another drive…)")); if (d.empty()) return;
    SYSTEMTIME t; GetLocalTime(&t); wchar_t day[16]; swprintf_s(day, L" %d-%02d-%02d", t.wYear, t.wMonth, t.wDay); auto h = std::make_shared<Haul>(); h->to = d; auto name = d + L"\\Light Wallpapers" + day, base = d + L"\\_Light Wallpapers.parcial"; h->dirs = {base, base + L"\\fondos"};
    Keep_(); Shelve(*h, LibraryDir(), base + L"\\fondos\\", false); h->files.push_back({ExePath(), base + L"\\LightWallpapers.exe"}); h->files.push_back({DataDir() + L"config.ini", base + L"\\config.ini"});
    auto j = new Task; j->name = Tr(L"Copia de seguridad", L"Backup"); j->work = [h, name, base](Task* t) {
        Scrap(base); bool on = Carry(*h, t); auto ini = base + L"\\config.ini"; if (!on || h->full || !Exists(ini) || !Exists(base + L"\\LightWallpapers.exe")) { Scrap(base); return; }
        WritePrivateProfileStringW(L"fondo", L"puesto", CfgGet(L"actual", L"").c_str(), ini.c_str()); for (auto& k : CfgKeys(L"fondo")) if (!k.rfind(L"original", 0) || !k.rfind(L"pantalla_", 0)) WritePrivateProfileStringW(L"fondo", k.c_str(), nullptr, ini.c_str());      // sin «actual», el otro PC apunta primero el fondo que tenía
        for (auto k : {L"actual", L"inicio", L"salva", L"salva_antes", L"posicion", L"vistas", L"sin_instalar", L"mirado", L"nueva", L"avisada", L"luego", L"pausa"}) WritePrivateProfileStringW(L"fondo", k, nullptr, ini.c_str());      // lo que es de este PC no viaja
        h->from = name; for (int k = 2; Exists(h->from); k++) h->from = name + L" (" + std::to_wstring(k) + L")";      // otra del mismo día va al lado: la anterior no se toca
        h->ok = !Halt(t) && Settle(base, h->from); if (!h->ok) Scrap(base);
    };
    j->done = [h](Task*) {
        if (h->full) { Say(Tr(L"No cabe: hacen falta ", L"Not enough room: it needs ") + std::to_wstring((h->all >> 20) + 64) + L" MB."); return; }
        if (!h->ok) { Say(Tr(L"No se ha podido hacer la copia. Comprueba que ese disco sigue conectado y deja escribir, y prueba otra vez. Las copias anteriores siguen igual.", L"The copy could not be made. Check that the drive is still connected and can be written to, then try again. Earlier copies are untouched.")); return; }
        if (h->lost) { Say(Tr(L"Copia hecha, pero no entera: ", L"Copy made, but not complete: ") + Left_(*h)); return; } Say(Tr(L"Copia lista. Funciona sola: ábrela desde ahí en cualquier PC, o recupérala desde «Acerca de».", L"Copy ready. It works by itself: open it from there on any PC, or bring it back from \"About\".")); Go(L"/select,\"" + h->from + L"\\LightWallpapers.exe\"");
    }; P.page = PAGE_HOME; Enqueue(j);
}
static std::vector<std::pair<std::wstring, std::wstring>> IniPart(const wchar_t* sec, const std::wstring& ini) {      // de la configuración de otra copia
    std::vector<wchar_t> b(1 << 20); std::vector<std::pair<std::wstring, std::wstring>> r; GetPrivateProfileSectionW(sec, b.data(), (DWORD)b.size(), ini.c_str()); for (auto p = b.data(); *p; p += wcslen(p) + 1) if (auto q = wcschr(p, L'='); q && q != p) r.push_back({std::wstring(p, q), q + 1}); return r;
}
static void Recover() {
    auto d = PickFolder(Tr(L"Elige la carpeta de la copia", L"Choose the folder of the copy")); if (d.empty()) return; if (!Exists(d + L"\\config.ini") && d.size() > 7 && !_wcsicmp(d.c_str() + d.size() - 7, L"\\fondos")) d.resize(d.size() - 7); auto ini = d + L"\\config.ini";
    if (!Exists(ini) || !Exists(d + L"\\fondos")) { Say(Tr(L"Ahí no hay ninguna copia: busca la carpeta que tiene dentro «fondos» y «config.ini».", L"There is no copy there: look for the folder that has \"fondos\" and \"config.ini\" inside.")); return; } if (!_wcsicmp((d + L"\\").c_str(), DataDir().c_str())) { Say(Tr(L"Esa es la carpeta que ya estás usando.", L"That is the folder you are already using.")); return; }
    int a = Prompt(Tr(L"Recuperar una copia", L"Bring back a copy"), Tr(L"Se traerán los fondos, sus nombres, favoritos y listas. Lo que ya tienes no se borra ni se cambia.\n\n¿Traer también los ajustes de la copia?", L"Wallpapers, names, favourites and lists are brought in. What you already have is not deleted or changed.\n\nBring the settings of the copy too?"), {Tr(L"Sí, todo", L"Yes, everything"), Tr(L"Solo los fondos", L"Wallpapers only"), Tr(L"Cancelar", L"Cancel")}); if (a < 0 || a > 1) return;
    auto h = std::make_shared<Haul>(); h->settings = !a; h->from = d; h->to = DataDir(); auto lib = LibraryDir(); h->dirs = {lib.substr(0, lib.size() - 1)}; auto j = new Task; j->name = Tr(L"Recuperar la copia", L"Bringing back the copy"); j->work = [h, d, lib, ini](Task* t) { Shelve(*h, d + L"\\fondos\\", lib, true); Meet(*h, lib, IniPart(L"huellas", ini), t); Carry(*h, t); };
    j->done = [h, ini](Task*) {
        if (h->full) { Say(Tr(L"No cabe: hacen falta ", L"Not enough room: it needs ") + std::to_wstring((h->all >> 20) + 64) + L" MB."); return; }
        Refresh(); auto in = [](const std::vector<Item>& all, const std::wstring& id) { return std::any_of(all.begin(), all.end(), [&](auto& i) { return !_wcsicmp(i.id.c_str(), id.c_str()); }); };      // solo los datos de los que están
        for (auto sec : {L"nombres", L"favoritos", L"color", L"vida", L"autores"}) for (auto& [was, v] : IniPart(sec, ini)) if (auto k = Renamed(*h, was); in(P.items, k) && CfgIn(sec, k).empty()) CfgPut(sec, k, v.c_str());
        for (auto sec : {L"galeria", L"traidos"}) for (auto& [k, was] : IniPart(sec, ini)) if (auto v = Renamed(*h, was); in(P.items, v) && CfgIn(sec, k).empty()) CfgPut(sec, k, v.c_str());
        for (auto& [k, v] : IniPart(L"listas", ini)) if (CfgIn(L"listas", k).empty()) { std::wstring all; for (size_t i = 0; i < v.size();) { auto e = std::min(v.find(L'|', i), v.size()); all += Renamed(*h, v.substr(i, e - i)) + L"|"; i = e + 1; } CfgPut(L"listas", k, all.c_str()); }
        std::wstring use; if (h->settings) { static const wchar_t* const ok[] = {L"fps", L"ahorro", L"bateria", L"juego", L"azar", L"atajos", L"musica", L"cede", L"raton", L"seguir", L"barras", L"fuerza", L"tono", L"tema", L"tema_a", L"tema_b", L"tinta", L"ambiente", L"esquinas", L"tamano", L"viveza", L"rejilla", L"orden", L"rotar", L"rotar_inicio", L"lista", L"horario", L"dia", L"noche", L"fondo_dia", L"fondo_noche", L"sonido", L"volumen", L"ausente", L"bucle", L"firma", L"avisar", L"sincro", L"calidad"};
            for (auto& [k, was] : IniPart(L"fondo", ini)) { auto v = Renamed(*h, was); if (k == L"actual" || (k == L"puesto" && use.empty())) use = v; for (auto o : ok) if (!_wcsicmp(o, k.c_str()) && (wcsncmp(o, L"fondo_", 6) || !v.rfind(L"lista:", 0) || in(P.items, v))) CfgSet(o, v); } for (auto& [k, v] : IniPart(L"parar", ini)) CfgPut(L"parar", k, v.c_str()); CfgSet(L"turno", L""); }
        Refresh(); Tc.clear(); if (P.rt) Redye(); else Theme(); Tune(); Tell(WMA_RELOAD); if (std::any_of(P.items.begin(), P.items.end(), [&](auto& i) { return i.id == use; })) Use(use); P.page = PAGE_HOME;
        Say(h->lost ? Left_(*h) : Tr(L"Copia recuperada. Archivos nuevos: ", L"Copy brought back. New files: ") + std::to_wstring(h->files.size()) + (h->had ? Tr(L"; ya estaban: ", L"; already here: ") + std::to_wstring(h->had) : std::wstring()) + (h->other ? Tr(L"; con otro nombre, porque el suyo ya estaba cogido: ", L"; renamed, because the name was taken: ") + std::to_wstring(h->other) : std::wstring()) + L".");
    }; P.page = PAGE_HOME; Enqueue(j);
}
// Lo que hace falta para entender un fallo. La carpeta del usuario se tapa.
static std::wstring Diagnosis() {
    auto reg = [](const wchar_t* v) { wchar_t b[128] = L""; DWORD n = sizeof b; RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", v, RRF_RT_REG_SZ, nullptr, b, &n); return std::wstring(b); }; DWORD ubr = 0, n = sizeof ubr; RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"UBR", RRF_RT_REG_DWORD, nullptr, &ubr, &n);
    std::wstring r = L"Light Wallpapers " APP_VERSION L"\r\nWindows " + reg(L"DisplayVersion") + L" (" + reg(L"CurrentBuildNumber") + L"." + std::to_wstring(ubr) + L")\r\n"; Com<IDXGIDevice> d; Com<IDXGIAdapter> a; DXGI_ADAPTER_DESC g{}; if (P.dev && SUCCEEDED(P.dev->QueryInterface(d.put())) && SUCCEEDED(d->GetAdapter(a.put())) && SUCCEEDED(a->GetDesc(&g))) r += std::wstring(Tr(L"Gráfica: ", L"Graphics: ")) + g.Description + L"\r\n";
    MEMORYSTATUSEX m{sizeof m}; GlobalMemoryStatusEx(&m); r += L"RAM: " + std::to_wstring((m.ullTotalPhys + (512 << 20)) >> 30) + L" GB\r\n"; for (size_t k = 0; k < P.mons.size(); k++) { auto& q = P.mons[k]; r += Tr(L"Pantalla ", L"Screen ") + std::to_wstring(k + 1) + L": " + std::to_wstring(q.rc.right - q.rc.left) + L"x" + std::to_wstring(q.rc.bottom - q.rc.top) + L" (" + std::to_wstring(q.rc.left) + L"," + std::to_wstring(q.rc.top) + L") " + std::to_wstring(int(q.hz + .5)) + L" Hz, " + (k < P.on.size() ? P.on[k].substr(0, P.on[k].find(L':')) : L"") + L"\r\n"; }
    r += std::wstring(Tr(L"Estado: ", L"State: ")) + StateText(P.state) + L"; " + std::to_wstring(CfgInt(L"fps", 30)) + L" fps; " + Tr(L"reparto ", L"layout ") + std::to_wstring(Layout()) + L"\r\n\r\n";
    if (HANDLE f = CreateFileW((DataDir() + L"registro.txt").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); f != INVALID_HANDLE_VALUE) { LARGE_INTEGER z{}, to{}; GetFileSizeEx(f, &z); to.QuadPart = std::max(0ll, z.QuadPart - 4000); SetFilePointerEx(f, to, nullptr, FILE_BEGIN); std::string s(4000, 0); DWORD got = 0; ReadFile(f, s.data(), 4000, &got, nullptr); CloseHandle(f); s.resize(got); if (got > 2 && !memcmp(s.data(), "\xEF\xBB\xBF", 3)) s.erase(0, 3); if (to.QuadPart) s.erase(0, s.find('\n') == s.npos ? 0 : s.find('\n') + 1); r += Wide(s); }
    wchar_t home[MAX_PATH] = L""; if (DWORD k = GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH); k > 3 && k < MAX_PATH) for (int at = 0; (at = FindStringOrdinal(FIND_FROMSTART, r.c_str(), -1, home, -1, TRUE)) >= 0;) r.replace(at, k, L"%USERPROFILE%"); for (size_t at = 0; (at = r.find(L"http", at)) != r.npos;) { auto e = r.find_first_of(L" \"'\r\n\t", at); r.replace(at, (e == r.npos ? r.size() : e) - at, L"<enlace>"); } return r;
}
static bool ToClip(const std::wstring& s) { if (!OpenClipboard(P.wnd)) return false; EmptyClipboard(); HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * 2); bool ok = false; if (g) { if (auto p = GlobalLock(g)) { memcpy(p, s.c_str(), (s.size() + 1) * 2); GlobalUnlock(g); ok = SetClipboardData(CF_UNICODETEXT, g) != nullptr; } if (!ok) GlobalFree(g); } CloseClipboard(); return ok; }
static void ReportBug() { bool ok = ToClip(Diagnosis()); Say(ok ? Tr(L"Diagnóstico copiado: pégalo (Ctrl+V) en el aviso que se abre. Repásalo antes; puede llevar nombres de tus archivos.", L"Diagnosis copied: paste it (Ctrl+V) in the page that opens. Check it first; it may include your file names.") : Tr(L"Cuenta qué ha pasado en la página que se abre.", L"Tell us what happened on the page that opens.")); Go(L"https://github.com/calviciemaster52/Light-Wallpapers/issues/new?template=fallo.yml"); }
// Tu fondo, quieto, también en la pantalla de bloqueo.
static void OnLock(const std::wstring& id) {
    auto ok = std::make_shared<bool>(false); auto t = new Task; t->name = Tr(L"Pantalla de bloqueo", L"Lock screen"); RECT r = {0, 0, 1920, 1080}; for (auto& m : P.mons) if (m.primary) r = m.rc; if (Z.id == id) Keep_();
    t->work = [ok, id, r](Task* t) { auto f = DataDir() + L"bloqueo.jpg"; int c = Run(ExePath(), L"--captura \"" + id + L"\" \"" + f + L"\" -1 " + std::to_wstring(r.right - r.left) + L" " + std::to_wstring(r.bottom - r.top) + L" 0", t->stop, [](const std::string&) {}); *ok = (c == 0 || c >= 10) && c != 99 && LockPicture(f); };
    t->done = [ok](Task*) { Say(*ok ? Tr(L"Puesto en la pantalla de bloqueo.", L"Set on the lock screen.") : Tr(L"Windows no ha dejado cambiar la pantalla de bloqueo. Mira en Configuración → Personalización → Pantalla de bloqueo.", L"Windows did not allow changing the lock screen. Check Settings → Personalisation → Lock screen.")); }; Enqueue(t);
}

// Declaraciones compartidas por los tres modos del programa: vigilante, reproductor y panel.
#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <map>
#include <windows.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#ifdef PRIVADO
#include "privado.h"      // escenas propias que no se publican; ver DESARROLLO.md
#endif

#define APP_NAME     L"Light Wallpapers"
#define APP_VERSION  L"7.4"
bool Trial();                           // variable FONDO_PRUEBA: otra copia, para probar sin tocar la que está en uso
#define HOST_CLASS   (Trial() ? L"LightWallpapersHostPrueba" : L"LightWallpapersHost")
#define PLAYER_CLASS L"LightWallpapersPlayer"
#define CREATOR_CLASS (Trial() ? L"LightCreatorPrueba" : L"LightCreator")
#define PANEL_CLASS  (Trial() ? L"LightWallpapersPanelPrueba" : L"LightWallpapersPanel")

enum : UINT {
    WMA_TRAY = WM_APP + 1,
    WMA_RELOAD,   // panel -> vigilante: ha cambiado la configuración
    WMA_READY,    // reproductor -> vigilante: primera imagen visible (wParam = HWND)
    WMA_STATUS,   // panel -> vigilante: devuelve HostState
    WMA_PAUSE,    // vigilante -> reproductor: wParam = pantallas que no se ven, un bit por pantalla (0 = se ven todas)
    WMA_FRAMES,   // diagnóstico: devuelve imágenes presentadas
    WMA_TOGGLE,   // alterna la pausa manual
    WMA_IMPORT,   // interno del panel: progreso de importación
    WMA_TUNED,    // optimizador -> panel: wParam porcentaje (101 = terminado)
    WMA_TUNE,     // panel -> vigilante -> reproductor: relee música, sonido, ratón y color sin reiniciarse
    WMA_NET,      // interno del panel: lo que trae la red
    WMA_LEAF,     // interno de las ventanas: hay miniaturas nuevas leídas
    WMA_GPU,      // interno de las ventanas: la gráfica ya está abierta
    WMA_SWAP,     // vigilante -> reproductor: cambia de fondo sin reiniciarse; devuelve 0 si esta vez no puede
    WMA_FRAME,    // escenario -> ventana: hay una imagen nueva
    WMA_LIBRARY,     // Light Creator -> panel: la biblioteca ha cambiado
    WMA_HEAVY,    // reproductor -> vigilante: este vídeo pesa de más, conviene aligerarlo
    WMA_NEWS,     // --mirar -> vigilante: hay una versión nueva
};

enum HostState { HS_STATIC, HS_PLAYING, HS_PAUSED, HS_ASLEEP, HS_MANUAL, HS_ERROR, HS_BATTERY, HS_RULE };

template <class T> struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com& o) : p(o.p) { if (p) p->AddRef(); }
    Com(Com&& o) noexcept : p(o.p) { o.p = nullptr; }
    ~Com() { reset(); }
    Com& operator=(Com o) { std::swap(p, o.p); return *this; }
    void reset() { if (p) { auto t = p; p = nullptr; t->Release(); } }
    T** put() { reset(); return &p; }
    T* operator->() const { return p; }
    operator T*() const { return p; }
};

// Textos en español para quien tiene Windows en español (o en otra lengua de España) y en inglés para los demás.
bool Spanish();
inline const wchar_t* Tr(const wchar_t* es, const wchar_t* en) { return Spanish() ? es : en; }

// Rutas y configuración. Los datos van junto al .exe si ahí hay un config.ini (modo portátil); si no, en la carpeta del usuario.
std::wstring ExePath();
std::wstring BaseDir();                 // carpeta del programa
std::wstring DataDir();                 // configuración, fondos y registro
std::wstring LibraryDir();
std::wstring CfgGet(const wchar_t* key, const wchar_t* def);
int  CfgInt(const wchar_t* key, int def); extern bool CfgOften;
void CfgSet(const wchar_t* key, const std::wstring& value);
std::wstring CfgIn(const wchar_t* section, const std::wstring& key);
void CfgPut(const wchar_t* section, const std::wstring& key, const wchar_t* value);     // nullptr borra
std::vector<std::wstring> CfgKeys(const wchar_t* section);
std::map<std::wstring, std::wstring> CfgAll(const wchar_t* section);      // la sección entera de una vez, con las claves en minúsculas
void Log(const wchar_t* fmt, ...);
bool Exists(const std::wstring& path);
bool Tracing();                         // variable FONDO_TRAZA: diagnóstico
void LowImpact();                       // modo eficiente y prioridad baja

// Escenas incluidas en el programa.
struct Scene { const wchar_t *id, *es, *en; bool flat, tunable; };      // flat: sin 3D; tunable: admite ajustes de color
const std::vector<Scene>& Scenes();

// Color de cada fondo, de -100 a 100. A cero no cuesta nada: va dentro de la misma cuenta que ya se hacía.
struct Look { int light = 0, contrast = 0, color = 0, hue = 0; bool any() const { return light || contrast || color || hue; } };
Look LookOf(const std::wstring& id);
void SetLook(const std::wstring& id, const Look& l);
bool Tunable(const std::wstring& id);

// Identificadores: "escena:ondas", "video:nombre", "imagen:nombre.jpg", "original"
bool NeedsPlayer(const std::wstring& id);        // lo mismo, o una imagen quieta con barras de música encima
bool IsAnimated(const std::wstring& id);         // también una imagen a la que se le ha dado movimiento
bool IsPicture(const std::wstring& id);
std::wstring PosterPath(const std::wstring& id, int w, int h, int fit = 0);     // las escenas tienen una por tamaño de pantalla
std::wstring VideoPath(const std::wstring& name);
std::wstring SoundPath(const std::wstring& name);      // su sonido: aparte si se convirtió, o el propio vídeo
struct LibItem { std::wstring id, title; };
std::vector<LibItem> Library();
std::wstring TitleOf(const std::wstring& id);
ULONGLONG Minutes();      // reloj en minutos
HANDLE Launch(const std::wstring& args, DWORD flags = 0);          // otra copia de este programa
bool PutProgram(const std::wstring& from, const std::wstring& to, const std::wstring& old);      // lo usan instalar y ponerse al día

// Pantallas, de izquierda a derecha. FONDO_PANTALLAS="x,y,ancho,alto,hz;..." las simula para hacer pruebas.
struct Monitor { std::wstring key, device; RECT rc, work; double hz; bool primary; };
std::vector<Monitor> Monitors();
std::wstring ScreensMark();      // resumen de las pantallas y su reparto, para saber si algo ha cambiado
// Ajustes propios de cada pantalla.
enum { FIT_AUTO, FIT_START, FIT_END, FIT_WHOLE, FIT_FILL, FIT_STRETCH };      // automático: entera, y los lados se rellenan con ella misma difuminada
inline bool SameShape(double w, double h, double W, double H) { double r = w * H / (h * W); return r > .985 && r < 1.015; }
struct ScreenOpts { bool still; int fps, speed, fit; double delay; };      // speed en tanto por ciento, delay en segundos
ScreenOpts OptionsOf(const Monitor& m);
int  TopFps();                                        // la fluidez más alta que se usa en alguna pantalla
void DropFitted(const std::wstring& name);            // borra sus imágenes fijas hechas a medida
std::wstring ScreenName(const Monitor& m);            // marca y modelo, si Windows lo sabe
RECT Bounds(const std::vector<Monitor>& m);
enum { LAY_SAME, LAY_EACH, LAY_SPAN };      // el mismo en todas, uno por pantalla, uno solo repartido entre todas
int Layout();
std::wstring WallpaperFor(const Monitor& m);
std::wstring OriginalFor(const std::wstring& monitor);     // el fondo que tenía el usuario; vacío si era un color liso
const void* Resource(const wchar_t* name, DWORD& size);     // datos incluidos en el .exe

int RunHost(HINSTANCE);
int RunPlayer(HINSTANCE, HWND host);
int RunPanel(HINSTANCE, const std::wstring& add, bool setup = false);
int RunShot(const std::wstring& id, const std::wstring& out, double time, int w, int h, int fit);   // tiempo negativo: la imagen inicial
int RunFilm(const std::wstring& id, const std::wstring& out, double secs, int w, int h, int fps);      // un fondo convertido en vídeo MP4; a cero, lo habitual. Escribe el avance, de 0 a 100, una línea cada vez
int RunBench(const std::wstring& id, int wide = 1920, int high = 1080);   int RunCheck(const std::wstring& id);
int RunApart(const std::wstring& what, const std::wstring& src, const std::wstring& to, const std::wstring& how);      // una conversión en un proceso aparte, sin permisos
int RunImport(const std::wstring& src);
int RunTune();       // optimiza en segundo plano los vídeos pendientes
int RunApply(bool quiet);      // prepara las imágenes fijas, las pone en Windows y avisa al vigilante
int RunNext();       // pasa al siguiente fondo
int RunBack();       // vuelve al anterior
void Remember(const std::wstring& id);      // apunta el fondo que se deja, para poder volver a él
enum { EXIT_CARD = 6 };      // el reproductor se cierra para empezar con otra gráfica: no es un fallo
int RunSaver(HINSTANCE);      // salvapantallas: el mismo reproductor, por encima de todo, hasta que se toca algo

// Porcentaje de 0 a 100 o, en negativo, qué se está haciendo a partir de ahora: cada paso empieza su propia cuenta.
using ProgressFn = void (*)(int percent, void* ctx);
enum { STEP_HELPER = -1, STEP_DOWNLOAD = -2, STEP_CONVERT = -3, STEP_CLEAN = -4, STEP_UPLOAD = -5, STEP_CHECK = -6 };

#include "creacion.h"
// Escenario: el dibujante del escritorio dentro de las ventanas del programa, en su propio hilo. Las medidas de LayerBox van de 0 a 1.
struct LayerBox { float x, y, w, h, c, s; };      // centro, media medida (en alturas) y giro
struct Stage; struct ID3D11Device; struct ID3D11DeviceContext; struct ID3D11Texture2D; struct ID2D1Multithread;
struct StageView { int gen, frame; bool ok, fresh, mine; double time; float cost; };      // gen: cambia con la textura; fresh: ya enseña lo último que se pidió; mine: es ese fondo y con esa forma, aunque falte el último retoque; cost: milisegundos por imagen
void StageOpen(HWND tell); void StageWarm(); float StageWarmed(); Stage* StageNew(int fps); void StageFree(Stage* s); void StageQuiet(bool quiet);      // tell recibe WMA_FRAME con cada imagen nueva
void StageId(Stage* s, const std::wstring& id, std::shared_ptr<const Creation> touch); void StageDoc(Stage* s, std::shared_ptr<const Creation> c); void StageSize(Stage* s, UINT w, UINT h); void StageShow(Stage* s, bool on);
void StageTime(Stage* s, double clock, bool play, double rate); void StageMouse(Stage* s, float x, float y, bool in); StageView StageSee(Stage* s); void StageLookNow(Stage* s); bool StageBox(Stage* s, int layer, LayerBox& b); float StageHeard(int k);
void StageLend(ID3D11Device* dev, ID3D11DeviceContext* ctx, ID2D1Multithread* lock); ID3D11Texture2D* StageTake(Stage* s); struct StageNote { int line = 0; std::wstring what; std::vector<std::string> said; }; StageNote StageSays(Stage* s, int layer, const std::string& code); std::wstring StageFault(const std::string& code);      // lo que dice un guion en marcha, o por qué se ha parado; y por qué la gráfica no admite un efecto propio
    void StageListen(bool on); void StageTune(); void StageTidy(); void StageHeed(); void StageFit(Stage* s, int fit); void StagePace(Stage* s, int fps); void StagePlain(Stage* s, bool on);      // la ventana presta su gráfica; StageTake: la última imagen, para pintarla
bool Already(const wchar_t* cls, int kind, const std::wstring& arg); void Leaving(HWND w); HWND OpenWindow_(const wchar_t* cls);      // OpenWindow_: la que está abierta, sin contar una que ya se está cerrando
      // una sola ventana de cada: si ya existe, o está naciendo, pasa a ella con lo que se traiga
int RunCreator(HINSTANCE, const std::wstring& what);      // Light Creator, en su propia ventana y su propio proceso

// Procesos auxiliares
std::wstring Tool(const wchar_t* exe, bool beside = true);      // un programa junto a este o en el PATH; vacío si no está
int Run(const std::wstring& exe, const std::wstring& args, HANDLE cancel, const std::function<void(const std::string&)>& line, bool errors = false);      // sin ventana, línea a línea; 99 si se cancela; errors: también su salida de errores
std::wstring ToolDir();                     // programas de ayuda que el usuario ha aceptado descargar
bool Reserved(const std::wstring& name);      // con, nul, com1...: nombres que Windows guarda para aparatos
std::string Utf8(const std::wstring& s);
std::wstring Wide(const std::string& s);

// Sonido. Los dos hilos duermen del todo mientras no se ve el fondo.
struct Heard { float band[64], mix[4], show; };      // bandas de 0 a 1; graves, medios, agudos y conjunto; presencia para dibujar las barras
std::vector<std::wstring> ListOf(const std::wstring& name); bool InList(const std::wstring& name, const std::wstring& id); void ListFlip(const std::wstring& name, const std::wstring& id);      // listas de fondos hechas por el usuario
bool SoundOn(); void PutSound(bool on); void PutVolume(int v);      // un solo interruptor para toda la app: encendido es encendido y con volumen
int SoundState();      // 0 apagado, 1 el fondo no tiene sonido, 2 calla porque suena otra cosa, 3 tapado, 4 sonando, 5 en pausa, 6 callado en el mezclador de Windows, 7 sin altavoces, 8 callado por el programa que se usa
struct SoundLink { HANDLE quit, seen; Heard heard; volatile LONGLONG at, when; volatile LONG shown, nudge; double length, speed, frame;      // frame: lo que avanza el vídeo con cada imagen; nudge: cuántas imágenes saltarse; -1, repetir una
    std::wstring file; SRWLOCK lock; volatile LONG song; volatile LONG wants = 1, covered = 0; };      // covered: el vídeo que suena está tapado, aunque se vea otra pantalla
           // wants: a la vista hay algo que sigue a la música
void StartSound(SoundLink* s); void WantSound(bool on); void PokeSound(); void HushSound(bool on);      // callado mientras se usa cierto programa

void SetSong(const std::wstring& file);      // el sonido del vídeo nuevo; vacío si no lleva
void TuneSound();      // relee los ajustes
bool LockPicture(const std::wstring& file);      // la pantalla de bloqueo de Windows
std::wstring Song(bool artist);      // la canción que suena en el PC, o su artista; vacío si no suena nada

// Red. Solo https, solo cuando el usuario abre la galería o añade un enlace.
bool IsLink(const std::wstring& s);
std::wstring Grab(const std::wstring& url, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error);      // enlace -> archivo temporal; «YTDLP» si falta el descargador
std::wstring NewTemp();      // una carpeta temporal nueva, acabada en «\» (vacío si no se puede); se borra con DropTemp
void DropTemp(const std::wstring& file);
void SweepTemp();                           // restos de otra vez que se cerró a medias
bool GetHelper(ProgressFn fn, void* ctx, HANDLE cancel);      // descarga el ayudante de vídeos de internet, con su huella comprobada
struct Shared { std::wstring id, kind, title, author, tag, license, date; UINT w = 0, h = 0, seconds = 0; ULONGLONG bytes = 0, thumbBytes = 0; std::string sha, thumbSha; ULONGLONG soundBytes = 0; std::string soundSha; int used = -1;      // used: veces que se ha descargado, si se sabe
    bool net = false, house = false, voted = false; std::wstring user, photo, state, reason; int votes = 0, reviews = 0, myStars = 0; float stars = 0; std::wstring myText; };      // desde «net», lo que solo sabe el servidor de cuentas: net, el archivo está en él; house, es de la casa y está en GitHub; state y reason, solo en lo propio y en lo que espera revisión
struct Upload { std::wstring id, title, author, tag, license; bool sound; };
enum { UP_OK, UP_MOVED, UP_STOPPED, UP_NET, UP_SPACE, UP_BAD, UP_SIGN, UP_PLACE, UP_START };
int GetUpdate(const std::wstring& version, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& moved, bool alone = false);      // baja la versión nueva, la comprueba y la deja puesta en el sitio de esta; falta abrirla. UP_MOVED: aquí no se puede escribir, y «moved» es la nueva, lista para instalarse. alone: sin nadie delante, exige la firma
bool UndoUpdate();      // vuelve a poner la versión anterior
bool Newer(const std::wstring& a, const wchar_t* b = APP_VERSION); bool NewsDue(); int LookNew(bool tell);      // mirar si hay versión nueva: queda en «nueva»; con tell, el vigilante avisa una sola vez. Devuelve 0 si se pudo mirar
bool SignRefused();      // la última versión que se intentó poner no llevaba una firma buena
bool SignOn(); bool SignedBy(const std::string& key, const std::wstring& version, const std::string& sha, std::string signature); bool MayInstall(const std::wstring& version, const std::string& sha, const std::string& signature, bool strict = false);      // la firma de las versiones nuevas: firma.cpp
int RunSigned(const std::wstring& file, const std::wstring& signature, const std::wstring& version, const std::wstring& key);      // solo para la prueba: 0 buena, 1 mala, 2 sin firma
bool Installed(); bool CanInstall(); std::wstring InstallDir(); bool Install(bool desktopIcon, bool startWithPc, bool rightClick); void NoteVersion();      // el programa se instala solo, para este usuario
std::vector<std::wstring> OldData(); int OldRules(const std::wstring& dir); void OldDone(const std::wstring& dir);      // carpetas de otras copias del programa con fondos que aquí faltan; si era la que se usaba al instalar esta (2, y manda en los ajustes; 1, parece que sí, y solo añade); y que ya se ha atendido
int RunInstalled(const std::wstring& flags); int RunUninstall(bool quiet); std::wstring ContextExe();
void DropOld_();      // el programa anterior, apartado al actualizar
bool GalleryIndex(std::vector<Shared>& out, std::wstring& newer);      // newer: versión publicada más reciente
void GalleryCounts(std::vector<Shared>& all);                          // apunta cuántas veces se ha descargado cada uno
std::wstring GalleryThumb(const Shared& s);                            // descarga la miniatura si falta; devuelve su ruta
std::wstring GalleryGet(const Shared& s, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error);
bool GalleryOwner();                                                   // este usuario puede retirar los fondos de la casa
bool GalleryDrop(const std::wstring& id, std::wstring& error);
std::wstring RulesPage();      // qué se guarda de una cuenta y las normas de la galería, en la web

// Importador. Devuelve el identificador creado, o vacío con el motivo en error.
void MendVideo(const std::wstring& file);      // arregla en el sitio un vídeo o sonido troceado recién descargado
std::wstring ImportFile(const std::wstring& src, bool smoothLoop, ProgressFn fn, void* ctx,
                        HANDLE cancel, std::wstring& error, const std::wstring& title = L"");      // title: cómo llamarlo, si el archivo no lo dice
// Fondos de otros programas que ya están en este PC. Solo se leen sus carpetas; no se cambia nada en ellas.
struct Found { std::wstring file, title, thumb, from; ULONGLONG bytes = 0; bool take = true, have = false, scene = false; };      // scene: de una escena solo se trae su imagen principal
std::vector<Found> FindOthers(int& other); std::wstring FoundKey(const std::wstring& file);      // other: los que solo funcionan en su programa (webs, escenas)
bool ExportClean(const std::wstring& id, const std::wstring& base, bool sound, Shared& out, ProgressFn fn, void* ctx, HANDLE cancel);      // copia para publicar, sin ningún dato oculto
static const ULONGLONG kGive = 50ull << 20; static const double kLongest = 180;      // lo que puede pesar lo que se sube a la galería
enum { FILM_GOOD, FILM_BAD, FILM_FLASH }; int SafeFilm(const std::wstring& film, const std::wstring& song, HANDLE cancel);      // un vídeo de la galería, ya bajado: el sonido, con el volumen a raya, y la imagen, sin destellos fuertes
int RunClean(const std::wstring& id, const std::wstring& base);      // prepara un fondo como para subirlo, sin subirlo
enum { SHOT_CONVERT = 2, SHOT_HEAVY = 4 };   // --captura devuelve 10 + estas marcas si el vídeo se ve, pero conviene convertirlo

// Escritorio
struct DesktopHost { HWND parent, after, worker; bool raised; };
bool FindDesktop(DesktopHost& d, bool anyway = false);
void RememberOriginal();
bool HasGame();                // hay un juego o vídeo a pantalla completa delante
std::wstring ProgramOf(HWND w);      // nombre del .exe de una ventana, en minúsculas
bool ContextMenu();            void SetContextMenu(bool on);
bool IconsHidden();            void ToggleIcons();
bool TaskbarAutoHide();        void SetTaskbarAutoHide(bool on);
bool DarkMode();               void SetDarkMode(bool on);
bool Transparency();           void SetTransparency(bool on);
bool AutoAccent();             void SetAutoAccent(bool on);
bool WindowAnimations();       void SetWindowAnimations(bool on);
bool Autostart();              void SetAutostart(bool on);     bool StaleAutostart(); bool StartsHere(); std::vector<std::wstring> LinkedExes(); int RunFix(); void FixPaths();
bool Saver();                  void SetSaver(bool on);

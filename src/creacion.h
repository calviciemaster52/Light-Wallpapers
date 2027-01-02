// Fondos creados con Light Creator: capas de abajo arriba; la primera es siempre el fondo. Todo son datos, nunca código que se ejecute.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
enum { LY_BACK, LY_IMAGE, LY_ZONE, LY_DUST, LY_EFFECT, LY_TEXT, LY_CLOCK, LY_MUSIC, LY_SHAPE, LY_GEN, LY_EMIT, LY_MODEL, LY_ADJ, LY_GROUP, LY_DRAW, LY_WORLD, LY_SOLID, LY_COUNT };
enum { V_X, V_Y, V_W, V_H, V_TURN, V_ALPHA, V_STYLE, V_FORCE, V_SPEED, V_SIZE, V_COUNT, V_DEPTH, V_BEAT, V_ROUND, V_MOVE, V_SWING, V_MIX, V_C1, V_C2, V_FONT, V_SHOW,
    V_BLEND, V_EDGE, V_C3, V_SOFT, V_SIDES, V_AREA, V_LIFE, V_SPREAD, V_GRAV, V_TURB, V_SIZE2, V_SPIN, V_PULL, V_SPACE, V_BOLD, V_ITALIC, V_FLIPX, V_FLIPY, V_TILTX, V_TILTY,
    V_MASK, V_MX, V_MY, V_MW, V_MH, V_MTURN, V_MSOFT, V_MINV, V_CLIP, V_LOCK, V_LOOP, V_OUT,
    V_Z, V_LONG, V_METAL, V_ROUGH, V_GLOW, V_CLEAR, V_SKIN, V_SKINS, V_BUMP, V_REPS, V_REPN, V_GAP, V_VARY, V_ORBIT, V_BANDS, V_YAW, V_PITCH, V_ZOOM, V_FOV, V_SUNA, V_SUNH, V_SUNF, V_AMB, V_FOG, V_FLOOR, V_FLOORY, V_SHINE, V_C4, V_N };      // de V_Z en adelante, lo del mundo 3D
enum { PT_SLIDE, PT_PICK, PT_COLOR, PT_FLIP };
enum { PG_PLACE, PG_LOOK, PG_MOVE, PG_REACT, PG_MASK, PG_MATTER, PG_REPEAT, PG_CAMERA, PG_LIGHT, PG_FLOOR, PG_N };      // apartados del panel de propiedades
struct Prop { const char* key; float lo, hi; int type, group; const wchar_t* name; const wchar_t* const* picks; };
struct Kind { const char* key; const wchar_t *icon, *name; int props[44]; const wchar_t* styles[40]; };      // props acaba en 0; la posición la tienen todas las que se pueden mover
extern const Prop kProps[V_N]; extern const Kind kKinds[LY_COUNT]; extern const wchar_t* const kMoves[13]; extern const wchar_t* const kFonts[9]; extern const wchar_t* const kGroups[PG_N]; extern const wchar_t* const kBlends[17]; extern const wchar_t* const kEases[9];

// Efectos que se apilan en una capa. p va siempre en las unidades de su definición.
struct FxParam { const wchar_t* name; float lo, hi, def; };
struct FxDef { const char* key; int group; const wchar_t* name; int passes; bool live; long color; FxParam p[5]; };      // live: cambia solo con el tiempo; color: -1 si no lleva
extern const FxDef kFx[]; extern const int kFxCount; extern const wchar_t* const kFxGroups[7]; int FxOf(const std::string& key);
struct Script; struct Fx { int id = 0; bool on = true; float p[5]{}; float color = 0; std::shared_ptr<const Script> own; };      // own: el guion de un efecto propio
 Fx NewFx(int id);

// Un guion con los valores de sus mandos. Lo lleva una capa (un comportamiento), un efecto propio o un generador propio. Ver guion.h.
struct Script { std::wstring name; std::string code; std::vector<std::pair<std::string, float>> dials; bool on = true; float Dial(const std::string& n, float def) const { for (auto& d : dials) if (d.first == n) return d.second; return def; } void Turn(const std::string& n, float v) { for (auto& d : dials) if (d.first == n) { d.second = v; return; } dials.push_back({n, v}); } bool operator==(const Script& o) const { return on == o.on && code == o.code && dials == o.dials; } };
struct Key { float t, v; int ease; };      // instante, valor y cómo se llega al siguiente
using Track = std::vector<Key>;
inline int FxProp(int fx, int p) { return 1000 + fx * 8 + p; }      // las propiedades de un efecto también se animan: 0 a 4 sus mandos, 5 su color
struct Layer {
    int kind = LY_BACK, asset = -1, mask = -1, uid = 0, parent = 0; std::wstring text, name, font; float v[V_N]{};      // text: lo que pone, o el nombre de la escena o del vídeo de fondo
    std::vector<Fx> fx; std::vector<Script> acts; std::shared_ptr<const Script> own; std::map<int, Track> keys; std::map<int, std::string> code;      // acts: comportamientos; own: el guion de un generador propio; fotogramas clave y fórmulas, por propiedad
    int style() const { return v[V_STYLE] > 0 ? int(v[V_STYLE]) : 0; }
    float* At(int prop) { if (prop < 1000) return prop >= 0 && prop < V_N ? &v[prop] : nullptr; int f = (prop - 1000) / 8, p = (prop - 1000) % 8; return f < (int)fx.size() && p < 6 ? p == 5 ? &fx[f].color : &fx[f].p[p] : nullptr; }
};
struct Creation { std::vector<Layer> layers; std::vector<std::shared_ptr<const std::string>> assets; float loop() const { return layers.empty() ? 0 : layers[0].v[V_LOOP]; } };
Layer NewLayer(int kind); void Limits(const Layer& l, int prop, float& lo, float& hi);      // margen de una propiedad, también de las de un efecto
float Along(const Track& k, float t);      // valor de una pista en un instante
void DropFx(Layer& l, int at); void MoveFx(Layer& l, int from, int to);      // con sus animaciones detrás

// Fórmulas: cuentas sueltas, sin bucles ni acceso a nada. Se traducen una vez a una lista corta de operaciones.
bool Scripted(const Creation& c, size_t layer);      // algún guion puede enseñar o usar esa capa
int PropByName(const std::string& folded);      // por su nombre en un guion, en español o en inglés; -1 si no existe
struct Env { float t = 0, p = 0, bass = 0, mid = 0, high = 0, vol = 0, mx = 0, my = 0, v = 0, i = 0, hour = 0, min = 0, sec = 0; };
struct Prog { std::vector<std::pair<unsigned char, float>> op; bool timed = false, heard = false, moused = false, flows = false; };      // timed: mira la hora; flows: cambia a cada instante
bool Compile(const std::string& s, Prog& p, std::wstring* why = nullptr); float Eval(const Prog& p, const Env& e);
extern const wchar_t* const kFormulas[][3];      // recetas listas: nombre y fórmula

bool OpenScene(const std::wstring& name);      // escena que puede servir de fondo a una creación
bool ParseCreation(const std::string& bytes, Creation& c);     std::string PackCreation(const Creation& c);
bool ReadCreation(const std::wstring& path, Creation& c);      bool SaveCreation(const std::wstring& path, const Creation& c);
std::wstring CreationPath(const std::wstring& name);           inline bool IsCreation(const std::wstring& id) { return id.rfind(L"creado:", 0) == 0; }
// «Personalizar»: retoques sobre cualquier fondo, sin tocarlo. Se guardan como una creación cuyo fondo (tipo 7) es «el original»: su capa base
// lleva volteo, zoom, giro, posición, color de alrededor y efectos; las demás son lo que se ponga encima.
std::wstring TouchPath(const std::wstring& id); bool ReadTouch(const std::wstring& id, Creation& c); bool SaveTouch(const std::wstring& id, const Creation& c); bool TouchMoves(const std::wstring& id); Creation NewTouch(); bool Touched(const Creation& c);      // Touched: cambia algo de verdad
std::shared_ptr<const std::string> CleanImage(const std::wstring& path, double side = 3840);      // copia sin datos ocultos, lista para guardar dentro, con side puntos como mucho de lado. Se abre en un proceso aparte
struct Opened { std::shared_ptr<const std::string> mesh, photo; float half = .5f; std::wstring why; }; Opened OpenSafely(bool model, const std::wstring& src, double side = 3840); HRESULT OpenAside(bool model, const std::wstring& src, const std::wstring& to, int side);      // abrir un modelo (o una foto) de fuera, aislado; half: media altura
std::shared_ptr<const std::string> PackPixels(const void* bgra, unsigned w, unsigned h);      // una máscara pintada, en PNG
std::wstring ClockText(int style, bool sample); std::wstring Fill(const std::wstring& text, bool sample); bool EverySecond(const std::wstring& text);      // EverySecond: lleva algún dato que cambia a cada segundo; Fill: cambia {hora}, {fecha}... por su valor

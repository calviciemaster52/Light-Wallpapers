// El lenguaje de los guiones: programar un fondo con pocas palabras, en español o en inglés. Un guion solo puede hacer cuentas, leer la hora, la
// música y el ratón, mover las capas de su propio fondo y dibujar. No puede abrir archivos, ni la red, ni nada del PC; y tiene un tope de trabajo
// y de memoria por imagen. El mismo lenguaje sirve para los efectos propios: entonces se traduce a un programa de la gráfica.
// No depende de Windows: se compila y se prueba en cualquier sistema (pruebas/guion).
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace guion {
struct Fault { int line = 0; std::wstring what; };      // línea desde 0
struct Dial { std::string name; std::wstring label; float value = 0, lo = 0, hi = 1; bool color = false; };      // un mando que el guion ofrece a quien use el fondo
enum In { I_T, I_DT, I_LOOP, I_BASS, I_MID, I_HIGH, I_VOL, I_MX, I_MY, I_DOWN, I_HOUR, I_MIN, I_SEC, I_DAY, I_MONTH, I_YEAR, I_WEEK, I_ASPECT, I_FRAME, I_N };
struct Shape { int kind; float x, y, a, b, size, soft, turn; uint32_t color; float alpha; };      // lo que dibuja un guion: 0 punto, 1 línea, 2 caja, 3 aro, 4 triángulo

// Lo que el guion ve de su fondo.
struct World {
    double in[I_N]{}; virtual ~World() = default;
    virtual bool Valid(int k) { return k >= 0 && k < Count(); } virtual int Sub(int, const std::string&) { return -1; }      // Sub: una parte de la capa, como uno de sus efectos
    virtual int Count() { return 0; } virtual int Named(const std::string&) { return -1; }      // por su nombre, sin acentos ni mayúsculas
    virtual int Prop(int, const std::string&) { return -1; } virtual double Get(int, int) { return 0; } virtual void Set(int, int, double) {}
    virtual std::string Text(int) { return ""; } virtual void SetText(int, const std::string&) {} virtual double Band(int) { return 0; }
};

struct Node { int kind = 0, line = 0; double num = 0; std::string s; std::vector<int> kids; };
struct Tree { std::vector<Node> n; int root = -1; std::vector<Dial> dials; std::vector<Fault> faults; bool ok() const { return faults.empty() && root >= 0; } };
std::string Translate(const std::string& source, bool english);      // las palabras del lenguaje, de un idioma al otro; los nombres propios y los comentarios no cambian
Tree Parse(const std::string& source); std::string Fold(const std::string& s);      // Fold: minúsculas, sin acentos y con _ en vez de espacios

struct Code; class Machine {      // un guion en marcha
public:
    Machine(); ~Machine(); bool Load(const std::string& source, std::vector<Fault>* why = nullptr); void Restart();
    bool Frame(World& w);      // falso si se ha parado por un fallo: ver fault
    void Turn(const std::string& dial, double v); bool flows() const, listens() const, looks() const, paints() const, reaches() const; double rest(double t) const;      // ¿cambia con el tiempo, con la música, con el ratón?; ¿dibuja?; ¿toca otras capas?; rest: segundos que puede pasar sin ejecutarse
    std::vector<Dial> dials; std::vector<Shape> shapes; std::vector<std::string> said; Fault fault; bool broken = false; long long spent = 0, budget = 500000;      // said: lo que ha dicho con «di»; spent: pasos de la última imagen
private:
    std::unique_ptr<Code> c;
};

// Efectos y generadores propios: de guion a HLSL. Devuelve el cuerpo listo para compilar; falla con su línea si pide algo que la gráfica no puede hacer. cost: el trabajo por punto, contando las vueltas
struct Pixel { std::string hlsl; std::vector<Dial> dials; bool flows = false, listens = false, looks = false, reads = false; long long cost = 0; std::vector<Fault> faults; bool ok() const { return faults.empty() && !hlsl.empty(); } };
Pixel ToPixel(const std::string& source);

struct Word { const char *es, *en; const wchar_t *what, *whatEn; int kind; };      // kind: 0 palabra clave, 1 función, 2 dato, 3 función solo para efectos
extern const Word kWords[]; extern const int kWordCount;
}

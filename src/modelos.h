// Formatos de modelos que no son ni glTF ni OBJ ni STL. Cada lector devuelve una sopa de triángulos o un glTF ya montado, y malla.cpp hace el resto.
// Todo lo que entra aquí viene de internet: cada número se comprueba antes de usarlo, y nada se reserva por lo que «dice» el archivo, sino por lo que trae.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
namespace traer {
// Los archivos que acompañan a un modelo (texturas, datos): se piden por el nombre que da el modelo. Vacío si no está o no es un nombre decente.
using Beside = std::function<std::string(const std::string&)>;
std::string Tidy(std::string name);      // «..\\x», «C:\\x», «\\\\servidor\\x»… vacío; lo demás, con barras normales y sin «./»
std::string Base(const std::string& name);      // solo el nombre, en minúsculas
bool Inflate(const uint8_t* p, size_t n, size_t most, bool zlib, std::string& out);      // deflate; false si está dañado o pasa de most
struct Zip {      // se lee entero en la memoria y no escribe nada en el disco, así que un nombre con trampa no puede salir de ninguna carpeta
    struct Entry { std::string name; uint32_t method = 0; size_t at = 0, packed = 0, size = 0; }; const std::string* d = nullptr; std::vector<Entry> all; mutable size_t left = size_t(600) << 20;
    bool Open(const std::string& bytes); std::string Get(size_t k) const; std::string Near(const std::string& from, const std::string& name) const; };      // Near: por su ruta desde la carpeta de «from» y, si no, por el nombre suelto
struct Soup { struct P { float p[3]{}, n[3]{}, t[2]{}; uint32_t c = 0xFFFFFF; }; std::vector<P> v; std::vector<uint32_t> i; bool normals = false, skin = false; const wchar_t *why = nullptr, *whyEn = nullptr; };      // skin: trae coordenadas de textura
void Ply(const std::string& d, Soup& s); void Off(const std::string& d, Soup& s); void Vox(const std::string& d, Soup& s); void ThreeMf(const std::string& d, Soup& s);
bool Fbx(const std::string& d, const Beside& beside, std::string& glb, const wchar_t*& why, const wchar_t*& whyEn);      // lo convierte en un .glb
std::string Picture(std::string d);      // una textura que Windows sepa abrir: los TGA pasan a BMP; lo que no es una imagen, vacío
}

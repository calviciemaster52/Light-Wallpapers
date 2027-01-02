// Cuerpos 3D: los que trae el programa, los de cuatro dimensiones y los modelos que se traen de fuera (GLB, glTF, VRM, FBX, OBJ, STL, 3MF, PLY, VOX, OFF y ZIP).
// No depende de Windows, así que se prueba en cualquier sistema.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
struct Vert { float p[3]; int8_t n[4]; float u, v; uint32_t c; };      // n[3]: el material que traía un modelo (0 si ninguno): 1 + aspereza * 62, y 63 más si es metal; c: color propio (0xFFFFFF si no tiene) y, en el byte alto, 255 si lleva el segundo color de la capa
struct Grip { uint8_t j[4], w[4]; };      // a qué huesos sigue un punto y cuánto a cada uno, de 0 a 255
struct Mesh { std::vector<Vert> v; std::vector<uint32_t> i; float half[3]{.5f, .5f, .5f}; bool ok() const { return !v.empty() && i.size() >= 3; }      // half: media medida en cada eje
    std::vector<Grip> skin; int bones = 0, frames = 0; float length = 0; std::vector<float> pose; bool alive() const { return frames > 1; } };      // un modelo con animación: pose lleva, por imagen y por hueso, tres filas de cuatro
void PoseAt(const Mesh& m, float time, float* to);      // los huesos en un instante, en bucle: bones * 12 números
enum { SO_CUBE, SO_SOFT, SO_BALL, SO_CYLINDER, SO_CONE, SO_PYRAMID, SO_DONUT, SO_CAPSULE, SO_KNOT, SO_DIAMOND, SO_CRYSTAL, SO_STAR, SO_HEART, SO_GEAR, SO_COIN, SO_SPRING, SO_DROP, SO_PLANET, SO_ROCK, SO_MOUNTAIN, SO_TREE, SO_PINE, SO_HOUSE, SO_TOWER, SO_MUSHROOM, SO_ROCKET, SO_TUBE, SO_4CUBE, SO_4TETRA, SO_4OCTA, SO_4CELL24, SO_TEXT, SO_MODEL, SO_N };
Mesh Solid(int kind, float fine = 1);      // fine: cuánto detalle, para cuando hay muchas copias pequeñas. Vacío para los de cuatro dimensiones, las letras y los modelos
struct Frame4 { std::vector<float> at; std::vector<std::pair<int, int>> edge; };      // at: x, y, z, w de cada esquina
const Frame4& Solid4(int kind);
// Las letras llegan ya partidas en triángulos y con sus contornos; aquí se les da grosor.
Mesh Extrude(const std::vector<float>& tris, const std::vector<std::vector<float>>& rings, float thick);
struct Model { Mesh mesh; std::vector<std::string> pictures; int grid = 1; std::wstring why, whyEn; };      // pictures: las texturas que traía dentro, en PNG o JPEG; con varias, los puntos ya cuentan con que se junten en una cuadrícula de grid × grid; why: por qué no se ha podido leer
Model ReadModel(const std::string& bytes, const std::string& ext, const std::function<std::string(const std::string&)>& beside = {});      // ext: en minúsculas y sin punto; beside: da los archivos que acompañan al modelo (texturas, .bin, .mtl), por su nombre
std::string PackMesh(const Mesh& m); bool ReadMesh(const std::string& d, Mesh& m); inline bool IsMesh(const std::string& d) { return d.compare(0, 8, "LWMESH1\n") == 0 || d.compare(0, 8, "LWMESH2\n") == 0; } inline bool IsAlive(const std::string& d) { return d.compare(0, 8, "LWMESH2\n") == 0; }      // como viaja dentro de una creación

// Cuentas y galería de la gente: lo que la ventana puede pedir al servidor. Todo espera a la red, así que se llama siempre desde otro hilo.
// El contrato con el servidor está en servidor/CONTRATO.md. La contraseña no sale nunca de este PC: solo lo que resulta de estirarla.
#pragma once
#include "common.h"
#include <functional>

struct Fault { std::string code, field; int wait = 0; explicit operator bool() const { return !code.empty(); } };      // vacío: todo ha ido bien. code: el del servidor, o «red» si no contesta
std::wstring FaultSaid(const Fault& f);      // dicho para una persona
std::wstring WaitSaid(long long seconds);      // «en 12 minutos»

struct Me { std::wstring user, name, photo; bool two = false, admin = false; int spare = 0; long long next = 0; };      // two: con verificación en dos pasos; spare: códigos de reserva sin usar; next: desde cuándo puede volver a subir
struct Review { std::wstring id, user, author, photo, text, date; int stars = 0; };
struct Seek { std::wstring text, tag, kind, author, license; int sort = 0, high = 0, sound = 0, stars = 0, days = 0; };      // author: «:casa», los de la casa; sort: 0 recientes, 1 votos, 2 nota, 3 ligeros; high: alto mínimo; sound: 1 con sonido, 2 sin él; stars: nota mínima
struct Maker { std::wstring user, name; int count = 0; };      // quien publica, y cuántos tiene; user vacío: los de la casa
struct Queue { std::vector<Shared> items; std::vector<Review> reviews; };      // lo que espera a que un administrador lo mire

bool CloudIn();      // hay una sesión abierta en este PC
std::wstring CloudUser(); std::string CloudToken();
Fault CloudStart(Me& me);      // al abrir la galería: renueva la sesión si le queda poco y dice de quién es
bool PassLeaked(const std::wstring& pass);      // está en una lista pública de contraseñas robadas; solo viajan 5 letras de su huella
void CloudWarm();      // adelanta la cuenta que el servidor pide contra los robots, mientras se rellena el formulario
Fault CloudJoin(const std::wstring& user, const std::wstring& name, const std::wstring& pass, std::wstring& recovery, HANDLE cancel);
Fault CloudEnter(const std::wstring& user, const std::wstring& pass, const std::wstring& code);
Fault CloudRecover(const std::wstring& user, const std::wstring& recovery, const std::wstring& pass, const std::wstring& code, std::wstring& fresh);
Fault CloudLeave(bool everywhere);
Fault CloudPass(const std::wstring& now, const std::wstring& pass, const std::wstring& code);
Fault CloudFreshCode(const std::wstring& pass, const std::wstring& code, std::wstring& recovery);
Fault CloudName(const std::wstring& name);
Fault CloudFace(const std::wstring& file);      // pone esa imagen de foto de perfil; vacío, la quita
std::wstring CloudFaceFile(const std::wstring& photo);      // la baja si falta y devuelve su ruta
Fault CloudExport(const std::wstring& file);      // todo lo que se guarda de la cuenta, a un archivo
Fault CloudErase(const std::wstring& pass, const std::wstring& code);
Fault CloudTwoStart(const std::wstring& pass, std::wstring& secret, std::wstring& link);
Fault CloudTwoOn(const std::wstring& code, std::vector<std::wstring>& spare);
Fault CloudTwoOff(const std::wstring& pass, const std::wstring& code);
Fault CloudTwoSpare(const std::wstring& pass, const std::wstring& code, std::vector<std::wstring>& spare);

Fault CloudList(const Seek& s, int page, std::vector<Shared>& out, bool& more);
Fault CloudMakers(const std::wstring& text, std::vector<Maker>& out);      // sin texto, los más votados
Fault CloudMine(std::vector<Shared>& out);
Fault CloudVote(const std::wstring& id, bool up, int& votes);
Fault CloudReviews(const std::wstring& id, int page, std::vector<Review>& out, bool& more);
Fault CloudReview(const std::wstring& id, int stars, const std::wstring& text);      // stars a cero, quita la que hubiera
Fault CloudReport(const std::wstring& id, bool review, int why, const std::wstring& text);      // why: 0 derechos, 1 inapropiado, 2 engañoso, 3 otro
Fault CloudEdit(const std::wstring& id, const std::wstring& title, const std::wstring& tags);
Fault CloudDrop(const std::wstring& id);
Fault CloudUpload(const Upload& u, std::wstring& state, std::wstring& born, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error);      // born: su identificador en la galería; error: lo que ha fallado antes de subir nada
Fault CloudQueue(Queue& q);
Fault CloudJudge(const std::wstring& id, bool review, bool good, const std::wstring& why);
Fault CloudBan(const std::wstring& user, bool on);

// Lo que pone red.cpp, el único archivo que usa internet.
struct Call { const wchar_t* verb; std::wstring path; std::string token; const wchar_t* type = nullptr; const void* body = nullptr; DWORD size = 0; int seconds = 20; };
int CloudSend(const Call& c, std::string& reply, size_t max, HANDLE cancel);      // el estado HTTP; 0 si no se ha podido hablar con el servidor
bool CloudFetch(const std::wstring& path, const std::wstring& to, ULONGLONG size, const std::string& sha, const std::string& token, size_t max);
std::wstring CloudReady(const Upload& u, Shared& s, ProgressFn fn, void* ctx, HANDLE cancel, std::wstring& error);      // la copia limpia de un fondo, medida y con sus huellas; devuelve la ruta sin extensión. Se borra con DropTemp
bool KindLooks(const std::wstring& file, const std::wstring& kind);      // comprobado entero por dentro: un «video», un «sonido», una «imagen» o un «creado»
std::wstring KindTail(const std::wstring& kind); bool GoodName(const std::wstring& id); std::wstring Tidy(const std::wstring& s, size_t max);

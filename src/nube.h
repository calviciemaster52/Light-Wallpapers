// La nube: ajustes y fondos propios guardados en la cuenta, cifrados en este PC con una llave que el servidor no tiene. Contrato: servidor/CONTRATO.md, «La nube».
// Todo espera a la red, así que se llama siempre desde otro hilo. Los motivos van en Fault::code y FaultSaid los dice para una persona. No decide cuándo guardar ni qué:
//   Encender:   VaultCode() → enseñarlo y que se guarde → VaultOn(). Siempre con un sí expreso.
//   Guardar:    VaultSave(). Si contesta «version», otro PC guardó después: VaultLoad(), juntar, VaultKept() y guardar otra vez.
//   Recuperar:  VaultLoad(), importar como un archivo ajeno lo que traiga, VaultKept() y VaultDrop().
#pragma once
#include "comunidad.h"

struct Vault { bool on = false, open = false, stale = false; long long version = 0, joined = 0, changed = 0; ULONGLONG bytes = 0, most = 0; int count = 0, many = 0; };      // open: este PC tiene la llave; stale: el código de recuperación ya no la abre y conviene sacar uno nuevo; joined: la última copia juntada aquí
struct VaultFile { std::wstring id, file; ULONGLONG size = 0; std::string key; bool here = false; };      // id: cómo lo llama la app, nunca una ruta; key: su nombre en la nube; here: al recuperar, ya está en este PC y no se ha bajado
struct VaultDone { bool saved = false; long long version = 0; int sent = 0, left = 0; ULONGLONG missing = 0; };      // saved: los ajustes están guardados, aunque algún fondo no; left: fondos que se quedan fuera; missing: bytes que faltan (a cero con left: son demasiados fondos)
struct VaultLoot { long long version = 0; std::string text; std::vector<VaultFile> files; int lost = 0; std::wstring dir; };      // version a cero: no hay nada guardado; lost: los que no han llegado enteros arriba

Fault VaultLook(Vault& v);      // «nube_sin»: el servidor aún no la tiene
std::wstring VaultCode();      // un código de recuperación nuevo, de 6 grupos
Fault VaultOn(const std::wstring& pass, const std::wstring& code, const std::wstring& recovery, bool fresh = false);      // «repetido»: ya se encendió en otro PC, basta VaultOpen. fresh: borra lo que hubiera y empieza de cero
Fault VaultOff(const std::wstring& pass, const std::wstring& code);      // la apaga y borra del servidor todo lo guardado
Fault VaultOpen(const std::wstring& pass, const std::wstring& code);      // abrirla en este PC. Al entrar ya se intenta sola. «nube_codigo»: hace falta VaultUnlock
Fault VaultUnlock(const std::wstring& pass, const std::wstring& code, const std::wstring& recovery);      // abrirla con el código de recuperación
Fault VaultSave(const std::string& text, const std::vector<VaultFile>& files, bool sure, VaultDone& done, ProgressFn fn, void* ctx, HANDLE cancel);      // files: todos los de este PC, los importantes primero. sure: aunque falten muchos de los que había («nube_menos»)
Fault VaultLoad(const std::vector<VaultFile>& mine, VaultLoot& loot, ProgressFn fn, void* ctx, HANDLE cancel);      // mine: los de este PC, para no bajar lo que ya está
Fault VaultKept(const VaultLoot& loot, const std::vector<std::string>& got);      // ya está junto: got, las «key» que se han quedado aquí. Lo que no se pudo importar sigue en la nube
void VaultDrop(VaultLoot& loot);      // borra lo bajado

// Lo que necesita comunidad.cpp para que la llave siga abriendo al cambiar la contraseña o el código.
struct VaultMove { std::wstring code; std::string pass, byCode; };
std::string VaultProof(const std::wstring& user, const std::wstring& recovery);      // lo que se manda en vez del código; uno de los antiguos va tal cual
Fault VaultRepass(const std::wstring& now, const std::wstring& pass, const std::string& salt, VaultMove& m); Fault VaultRecode(const std::wstring& pass, VaultMove& m);
Fault VaultRecover(const std::wstring& user, const std::wstring& recovery, const std::wstring& pass, const std::string& salt, VaultMove& m); bool VaultLanded(const std::wstring& user, const std::wstring& recovery);
void VaultForget(const std::wstring& user, bool all);      // all: la cuenta ya no existe
int VaultTrial();      // comprueba el cifrado con los valores del contrato; cuántos fallan

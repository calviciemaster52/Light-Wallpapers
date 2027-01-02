// La firma de las versiones nuevas. La huella que da GitHub dice que el archivo ha llegado entero, pero sale de la misma cuenta que el archivo: quien
// entrara en ella podría cambiar los dos. La firma solo la puede hacer quien tiene la clave privada, que no está en el repositorio ni en el programa.
// Es ECDSA P-256 sobre un texto con la versión y la huella, así que una firma buena no sirve ni para otro archivo ni para otra versión.
// Cómo se crea la clave y dónde se guarda: DESARROLLO.md, «Firma de las versiones».
#include "common.h"
#include <bcrypt.h>

// La clave pública del dueño (X e Y, 128 cifras), de enero de 2027. Vacía no se comprobaría nada.
static const char kSigner[] = "5a377a52dc9dde9136c7ea6792db75bc9284cc5dbcaf817d15ffdb0aaf184510ec6f013c442516aa3cf67717c5a6f402ef13adb7b8d1987a03a99973481c1cd7";
// En la primera versión que la lleva solo se anota en registro.txt. Cuando haya salido al menos una versión firmada y comprobada, aquí va «true»:
// entonces lo que no lleve una firma buena no se instala.
static const bool kDemand = false;

static bool Bytes(const std::string& hex, std::vector<BYTE>& out, size_t want) {
    out.clear(); if (hex.size() != want * 2) return false;
    auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    for (size_t k = 0; k < hex.size(); k += 2) { int a = digit(hex[k]), b = digit(hex[k + 1]); if (a < 0 || b < 0) return false; out.push_back(BYTE(a << 4 | b)); }
    return true;
}
bool SignedBy(const std::string& key, const std::wstring& version, const std::string& sha, std::string signature) {
    while (!signature.empty() && (signature.back() == '\n' || signature.back() == '\r' || signature.back() == ' ')) signature.pop_back();
    std::vector<BYTE> pub, sig; if (!Bytes(key, pub, 64) || !Bytes(signature, sig, 64) || sha.size() != 64) return false;
    std::string said = "Light Wallpapers\n" + Utf8(version) + "\n" + sha + "\n"; BYTE hash[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)said.data(), ULONG(said.size()), hash, sizeof hash)) return false;
    std::vector<BYTE> blob(sizeof(BCRYPT_ECCKEY_BLOB) + 64); auto head = (BCRYPT_ECCKEY_BLOB*)blob.data(); head->dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC; head->cbKey = 32; std::copy(pub.begin(), pub.end(), blob.begin() + sizeof(BCRYPT_ECCKEY_BLOB));
    BCRYPT_KEY_HANDLE k = nullptr; if (BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &k, blob.data(), ULONG(blob.size()), 0)) return false;
    bool good = BCryptVerifySignature(k, nullptr, hash, sizeof hash, sig.data(), ULONG(sig.size()), 0) == 0; BCryptDestroyKey(k); return good;
}
static volatile LONG Refused = 0; bool SignRefused() { return Refused != 0; }
bool SignOn() { return kSigner[0] != 0; }
bool MayInstall(const std::wstring& version, const std::string& sha, const std::string& signature, bool strict) {
    if (!SignOn() || SignedBy(kSigner, version, sha, signature)) return true;
    Log(signature.empty() ? L"la versión %s no trae firma" : L"la firma de la versión %s no es buena", version.c_str()); InterlockedExchange(&Refused, kDemand); return !kDemand && !strict;
}

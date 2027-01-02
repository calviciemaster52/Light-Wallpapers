// Prueba de src/comunidad.cpp contra el servidor de verdad puesto en marcha en este equipo. No toca internet.
// Necesita FONDO_SERVIDOR=http://127.0.0.1:puerto, FONDO_CARPETA con una carpeta vacía y el servidor recién arrancado. Se enlaza con todos los .cpp de src.
// Uso: prueba.exe <imagen cualquiera>. Devuelve cuántas comprobaciones han fallado.
#include "../../src/comunidad.h"
#include <bcrypt.h>
#include <cstdio>
#include <ctime>

static int bad = 0, done = 0;
static void Check(const char* what, bool ok, const Fault& f = {}) { done++; if (!ok) { bad++; printf("FALLA %s [%s %s %d]\n", what, f.code.c_str(), f.field.c_str(), f.wait); } else printf("bien  %s\n", what); fflush(stdout); }
static std::wstring Totp(const std::wstring& secret, int step = 0) {
    std::vector<BYTE> key; UINT acc = 0; int bits = 0; for (auto c : secret) { acc = acc << 5 | (c >= L'A' ? c - L'A' : c - L'2' + 26); if ((bits += 5) >= 8) key.push_back(BYTE(acc >> (bits -= 8))); }
    unsigned long long t = _time64(nullptr) / 30 + step; BYTE m[8], d[20]; for (int k = 7; k >= 0; k--, t >>= 8) m[k] = BYTE(t); BCRYPT_ALG_HANDLE h; BCryptOpenAlgorithmProvider(&h, BCRYPT_SHA1_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG); BCRYPT_HASH_HANDLE g; BCryptCreateHash(h, &g, nullptr, 0, key.data(), (ULONG)key.size(), 0); BCryptHashData(g, m, 8, 0); BCryptFinishHash(g, d, 20, 0); BCryptDestroyHash(g); BCryptCloseAlgorithmProvider(h, 0);
    int o = d[19] & 15; UINT v = ((d[o] & 127) << 24 | d[o + 1] << 16 | d[o + 2] << 8 | d[o + 3]) % 1000000; wchar_t s[8]; swprintf_s(s, L"%06u", v); return s;
}
int wmain(int n, wchar_t** a) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); Me me; Fault f; std::wstring rec, rec2, secret, link; std::vector<std::wstring> spare; HANDLE no = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    Check("sin sesión al empezar", !CloudIn()); CloudWarm();
    f = CloudJoin(L"ana_1", L"Ana Ñandú", L"contraseña larga", rec, no); Check("crear cuenta", !f && rec.size() == 29 && CloudIn(), f);
    f = CloudStart(me); Check("quién soy", !f && me.user == L"ana_1" && me.name == L"Ana Ñandú" && !me.two && !me.admin, f);
    f = CloudJoin(L"ana_1", L"Otra", L"contraseña larga", rec2, no); Check("usuario repetido", f.code == "usuario_ocupado", f); f = CloudJoin(L"Ana!", L"Otra", L"contraseña larga", rec2, no); Check("usuario que no vale", f.code == "datos" && f.field == "usuario", f);
    f = CloudName(L"Ana www.ejemplo.com"); Check("nombre con enlace", f.code == "datos" && f.field == "nombre", f); f = CloudName(L"Ana B"); Check("cambiar nombre", !f, f);
    if (n > 1) { f = CloudFace(a[1]); Check("poner foto", !f, f); f = CloudStart(me); Check("foto puesta", !f && !me.photo.empty() && me.name == L"Ana B", f); Check("bajar foto", Exists(CloudFaceFile(me.photo))); f = CloudFace(L""); Check("quitar foto", !f, f); }
    f = CloudLeave(false); Check("salir", !f && !CloudIn(), f); f = CloudEnter(L"ana_1", L"otra contraseña", L""); Check("contraseña mala", f.code == "credenciales", f); f = CloudEnter(L"nadie_9", L"otra contraseña", L""); Check("usuario que no existe, misma respuesta", f.code == "credenciales", f);
    f = CloudEnter(L"ana_1", L"contrasen\u0303a larga", L""); Check("entrar con la ñ escrita de otra forma", !f && CloudIn(), f);
    f = CloudPass(L"mala mala", L"nueva contraseña", L""); Check("cambiar con la actual mal", f.code == "credenciales", f); f = CloudPass(L"contraseña larga", L"nueva contraseña", L""); Check("cambiar contraseña", !f, f);
    f = CloudTwoStart(L"nueva contraseña", secret, link); Check("empezar dos pasos", !f && secret.size() >= 16, f); f = CloudTwoOn(L"000000", spare); Check("código malo", f.code == "codigo", f); f = CloudTwoOn(Totp(secret, -1), spare); Check("activar dos pasos", !f && spare.size() == 10, f);
    CloudLeave(false); f = CloudEnter(L"ana_1", L"nueva contraseña", L""); Check("pide el código", f.code == "falta_codigo", f); f = CloudEnter(L"ana_1", L"nueva contraseña", Totp(secret)); Check("entrar con código", !f, f);
    CloudLeave(false); f = CloudEnter(L"ana_1", L"nueva contraseña", spare.empty() ? L"" : spare[0]); Check("entrar con código de reserva", !f, f); f = CloudStart(me); Check("queda uno menos", !f && me.two && me.spare == 9, f);
    f = CloudTwoSpare(L"nueva contraseña", spare.size() > 1 ? spare[1] : L"", spare); Check("códigos nuevos", !f && spare.size() == 10, f); f = CloudFreshCode(L"nueva contraseña", spare.empty() ? L"" : spare[0], rec2); Check("código de recuperación nuevo", !f && rec2.size() == 29 && rec2 != rec, f);
    CloudLeave(false); f = CloudRecover(L"ana_1", rec, L"tercera contraseña", spare.size() > 1 ? spare[1] : L"", link); Check("el código viejo no vale", f.code == "credenciales", f); f = CloudRecover(L"ana_1", rec2, L"tercera contraseña", spare.size() > 2 ? spare[2] : L"", link); Check("recuperar la cuenta", !f && CloudIn() && link.size() == 29, f);
    f = CloudTwoOff(L"tercera contraseña", spare.size() > 3 ? spare[3] : L""); Check("quitar dos pasos", !f, f);
    std::vector<Shared> v; bool more = true; f = CloudList({}, 1, v, more); Check("lista", !f && !more, f); printf("      %zu fondos\n", v.size()); Check("los 14 de la casa", v.size() == 14); auto id = v.empty() ? std::wstring() : v[0].id; int votes = -1;
    f = CloudVote(id, true, votes); Check("votar", !f && votes == 1, f); f = CloudVote(id, true, votes); Check("votar dos veces cuenta una", !f && votes == 1, f); f = CloudReview(id, 4, L"Muy bonito, ñam «€»"); Check("reseñar", !f, f); f = CloudReview(id, 4, L"mira http://malo.com"); Check("reseña con enlace", f.code == "datos" && f.field == "texto", f);
    v.clear(); Seek q; q.sort = 1; f = CloudList(q, 1, v, more); Check("el más votado, primero", !f && !v.empty() && v[0].id == id && v[0].voted && v[0].votes == 1 && v[0].myStars == 4 && v[0].stars == 4 && v[0].myText == L"Muy bonito, ñam «€»", f); std::vector<Review> r; f = CloudReviews(id, 1, r, more); Check("leer reseñas", !f && r.size() == 1 && r[0].stars == 4 && r[0].author == L"Ana B", f);
    v.clear(); q = {}; q.text = L"zzzz no está"; f = CloudList(q, 1, v, more); Check("buscar lo que no hay", !f && v.empty(), f); f = CloudReport(id, false, 2, L"prueba"); Check("denunciar", !f, f); f = CloudVote(id, false, votes); Check("quitar voto", !f && votes == 0, f); f = CloudReview(id, 0, L""); Check("quitar reseña", !f, f); f = CloudVote(L"no-existe-12345678", true, votes); Check("votar lo que no existe", f.code == "no_existe", f);
    if (n > 1) {      // se sube de verdad: la app lo limpia, lo trocea y el servidor lo mira por dentro
        auto lib = LibraryDir(); CreateDirectoryW(lib.c_str(), nullptr); CopyFileW(a[1], (lib + L"prueba.jpg").c_str(), FALSE); std::wstring state, error; Upload u{L"imagen:prueba.jpg", L"Fondo de prueba", L"", L"Naturaleza,Retro", L"CC BY 4.0", false}; auto tell = [](int p, void*) { if (p % 20 == 0) { printf("      paso %d\n", p); fflush(stdout); } };
        f = CloudUpload(u, state, tell, nullptr, no, error); printf("      %ls\n", error.c_str()); Check("subir", !f && state == L"revision", f); f = CloudUpload(u, state, tell, nullptr, no, error); Check("segunda subida en la hora", f.code == "limite_subida" && f.wait > 3000, f);
        v.clear(); f = CloudMine(v); Check("mis fondos", !f && v.size() == 1 && v[0].state == L"revision" && v[0].tag == L"Naturaleza,Retro", f); if (!v.empty()) { Check("ver la miniatura propia", Exists(GalleryThumb(v[0]))); f = CloudEdit(v[0].id, L"Otro título", L"Ciudad"); Check("cambiar título", !f, f); auto file = GalleryGet(v[0], nullptr, nullptr, no, error); Check("bajar el propio", !file.empty() && Exists(file)); DropTemp(file); f = CloudDrop(v[0].id); Check("retirar", !f, f); }
    }
    auto out = DataDir() + L"datos.json"; f = CloudExport(out); Check("exportar mis datos", !f && Exists(out), f); f = CloudErase(L"mala mala", L""); Check("borrar con contraseña mala", f.code == "credenciales", f); f = CloudErase(L"tercera contraseña", L""); Check("borrar la cuenta", !f && !CloudIn(), f); f = CloudEnter(L"ana_1", L"tercera contraseña", L""); Check("ya no existe", f.code == "credenciales", f);
    printf("%d comprobaciones, %d fallan\n", done, bad); return bad;
}

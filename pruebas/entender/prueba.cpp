// Que el buscador entienda lo que escribe la gente, con sus erratas. Se compila y se ejecuta en cualquier sitio:
//   g++ -std=c++20 -O1 -Wall -Wextra -fsanitize=address,undefined -Isrc pruebas/entender/prueba.cpp -o /tmp/entender && /tmp/entender
#include "ordenes.h"
#include <cstdio>
#include <random>

static int bad = 0;
static std::string U(const std::wstring& s) { std::string r; for (wchar_t c : s) { unsigned u = c; if (u < 128) r += char(u); else if (u < 2048) { r += char(192 | u >> 6); r += char(128 | (u & 63)); } else { r += char(224 | u >> 12); r += char(128 | (u >> 6 & 63)); r += char(128 | (u & 63)); } } return r; }
static void Is(bool ok, const std::string& what) { if (!ok) { bad++; printf("FALLO  %s\n", what.c_str()); } }

int main() {
    std::vector<Named> all; for (auto& o : kOrders) all.push_back(Learn(o.es, std::wstring(o.en) + L" " + o.more));
    auto find = [&](const std::wstring& t) { auto q = Understand(t); int best = -1; float top = .44f; for (size_t k = 0; k < all.size(); k++) if (float s = Score(q, all[k]) + kOrders[k].bias; Score(q, all[k]) > 0 && s > top) { top = s; best = int(k); } return best; };
    struct { const wchar_t* typed; int id; int will; } say[] = {
        {L"quitar sonido", OR_SOUND, -1}, {L"QUITA EL SONIDO", OR_SOUND, -1}, {L"silenciar", OR_SOUND, -1}, {L"que no suene", OR_SOUND, -1}, {L"pon el sonido", OR_SOUND, 1}, {L"sin sonido", OR_SOUND, -1}, {L"turn off sound", OR_SOUND, -1}, {L"turn on sound", OR_SOUND, 1}, {L"mute", OR_SOUND, -1}, {L"no quiero sonido", OR_SOUND, -1},
        {L"ocultar iconos", OR_ICONS, -1}, {L"quita los iconos del escritorio", OR_ICONS, -1}, {L"mostrar iconos", OR_ICONS, 1}, {L"desactivar ocultar iconos", OR_ICONS, 1}, {L"activa ocultar iconos", OR_ICONS, -1}, {L"hide icons", OR_ICONS, -1},
        {L"siguiente", OR_NEXT, 0}, {L"cambia de fondo", OR_NEXT, 0}, {L"otro fondo", OR_NEXT, 0}, {L"next", OR_NEXT, 0}, {L"anterior", OR_BACK, 0}, {L"volver al de antes", OR_BACK, 1},
        {L"para el fondo", OR_PAUSE, -1}, {L"pausar", OR_PAUSE, -1}, {L"reanudar", OR_PAUSE, 1}, {L"pausa", OR_PAUSE, -1},
        {L"añadir video", OR_ADD, 0}, {L"poner un vídeo", OR_ADD, 1}, {L"poner una foto", OR_ADD, 1}, {L"subir imagen", OR_ADD, 0}, {L"youtube", OR_LINK, 0}, {L"pegar enlace", OR_LINK, 0}, {L"wallpaper engine", OR_BRING, 0},
        {L"volumen 30", OR_VOLUME, 0}, {L"volumen al 30%", OR_VOLUME, 0}, {L"volumne 40", OR_VOLUME, 0}, {L"60 fps", OR_FPS, 0}, {L"60fps", OR_FPS, 0}, {L"más fluido", OR_FPS, 0},
        {L"cambiar cada 15 minutos", OR_ROTATE, 0}, {L"cambiar cada hora", OR_ROTATE, 0}, {L"un fondo distinto cada dia", OR_ROTATE, 0},
        {L"gasta mucho", OR_SAVER, 0}, {L"modo ahorro", OR_SAVER, 0}, {L"va lento", OR_SAVER, 0}, {L"maxima calidad", OR_BEST, 0},
        {L"no se mueve", OR_STILL, -1}, {L"mi fondo no se mueve", OR_STILL, -1}, {L"por qué no se mueve el fondo", OR_STILL, -1}, {L"fondo congelado", OR_STILL, 0}, {L"no funciona", OR_STILL, -1}, {L"no se oye", OR_SILENT, -1}, {L"no hay sonido", OR_SILENT, -1},
        {L"modo oscuro", OR_DARK, 0}, {L"modo claro", OR_DARK, 0}, {L"ventana clara", OR_PALE, 0}, {L"colores al azar", OR_CHANCE, 0}, {L"barra de tareas", OR_TASKBAR, 0}, {L"encender con el pc", OR_BOOT, 1}, {L"arrancar con windows", OR_BOOT, 0}, {L"salvapantallas", OR_SAVERSCREEN, 0}, {L"raton", OR_MOUSE, 0}, {L"que se mueva con la musica", OR_MUSIC, 0},
        {L"galeria", OR_GALLERY, 0}, {L"ajustes", OR_SETTINGS, 0}, {L"configuracion", OR_SETTINGS, 0}, {L"pantallas", OR_SCREENS, 0}, {L"dos monitores", OR_SCREENS, 0}, {L"crear un fondo", OR_CREATE, 0}, {L"sorprendeme", OR_SURPRISE, 0}, {L"personalizar", OR_CUSTOM, 0}, {L"colores", OR_CUSTOM, 0},
        {L"copia de seguridad", OR_BACKUP, 0}, {L"que teclas hay", OR_HINTS, 0}, {L"lista de atajos", OR_HINTS, 0}, {L"letra mas grande", OR_SIZE, 0}, {L"agrandar el texto", OR_SIZE, 0}, {L"atajos de teclado", OR_KEYS, 0}, {L"recuperar copia", OR_RESTORE, 0}, {L"desinstalar", OR_ABOUT, 0}, {L"actualizar", OR_UPDATE, 0}, {L"ayuda", OR_GUIDES, 0}, {L"como funciona", OR_GUIDES, 0}, {L"error", OR_BUG, 0}, {L"version", OR_ABOUT, 0}};
    for (auto& s : say) { int k = find(s.typed); auto q = Understand(s.typed); Is(k >= 0 && kOrders[k].id == s.id, "«" + U(s.typed) + "» da «" + (k < 0 ? "nada" : U(kOrders[k].es)) + "»"); Is(q.will == s.will, "«" + U(s.typed) + "»: voluntad " + std::to_string(q.will)); }

    // Cada orden se encuentra por su propio nombre, en los dos idiomas
    for (auto& o : kOrders) for (auto n : {o.es, o.en}) { int k = find(n); Is(k >= 0 && kOrders[k].id == o.id, "el nombre «" + U(n) + "» da «" + (k < 0 ? "nada" : U(kOrders[k].es)) + "»"); }

    // Números y tiempos
    Is(Understand(L"volumen al 30%").number == 30, "30 %"); Is(Understand(L"60fps").number == 60, "60fps"); Is(Understand(L"cada 15 minutos").minutes == 15, "15 minutos"); Is(Understand(L"cada hora").minutes == 60, "cada hora"); Is(Understand(L"media hora").minutes == 30, "media hora"); Is(Understand(L"cada 2 horas").minutes == 120, "2 horas"); Is(Understand(L"cada día").minutes == 1440, "cada día"); Is(Understand(L"999999999999").number == -1, "número enorme");

    // Encender y apagar, también con los que se llaman al revés
    Is(!Wanted(Understand(L"quitar sonido"), true, false), "quitar sonido"); Is(Wanted(Understand(L"quitar iconos"), false, true), "quitar iconos"); Is(!Wanted(Understand(L"mostrar iconos"), true, true), "mostrar iconos"); Is(Wanted(Understand(L"modo oscuro"), false, false), "sin verbo, alterna");

    // Lo que no tiene sentido no encuentra nada, y nada de lo que se escriba lo rompe
    for (auto t : {L"", L" ", L"xqzw", L"¿?", L"«»", L"el la los"}) Is(find(t) < 0, "«" + U(t) + "» no debería dar nada");
    std::mt19937 dice(5); for (int n = 0; n < 12000; n++) { std::wstring t; int len = dice() % 61; for (int k = 0; k < len; k++) t += dice() % 3 ? wchar_t(L"aeiosnrtl 0123456789"[dice() % 20]) : wchar_t(dice() % 0xFFFF + 1); if (n % 100) { auto q = Understand(t); for (size_t k = 0; k < 4; k++) Score(q, all[(n + k) % all.size()]); } else find(t); }
    puts(bad ? "HAY FALLOS" : "Todo bien."); return bad != 0;
}

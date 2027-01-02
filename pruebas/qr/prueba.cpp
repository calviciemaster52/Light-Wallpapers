// Dibuja en texto el código QR de lo que se le pase, para que un lector de verdad compruebe que lo entiende (ver pruebas/qr/prueba.py).
#include "../../src/qr.h"
#include <cstdio>
int main(int n, char** a) { Qr q(n > 1 ? a[1] : ""); for (int y = 0; y < q.size; y++) { for (int x = 0; x < q.size; x++) putchar(q.At(x, y) ? '#' : '.'); putchar('\n'); } return q.size ? 0 : 1; }

// Código QR para pasar la clave de la verificación en dos pasos al móvil sin teclearla. Se hace aquí: enviarla a una web para que la dibuje sería regalarla.
// Norma ISO/IEC 18004, modo de bytes, corrección M, versiones 1 a 15 (hasta 412 bytes). No depende de Windows: se prueba en pruebas\qr.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

struct Qr {
    int size = 0; std::vector<char> dark, fixed; bool At(int x, int y) const { return dark[size_t(y * size + x)] != 0; }
    explicit Qr(const std::string& text) {
        static const int ecc[] = {0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24}, blocks[] = {0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10}; int v = 1, room = 0;
        for (;; v++) { if (v > 15) return; room = Raw(v) / 8 - ecc[v] * blocks[v]; if (int(text.size()) * 8 + 4 + (v < 10 ? 8 : 16) <= room * 8) break; }
        std::vector<char> bits; auto put = [&](unsigned n, int len) { while (len--) bits.push_back(char(n >> len & 1)); }; put(4, 4); put((unsigned)text.size(), v < 10 ? 8 : 16); for (unsigned char c : text) put(c, 8);
        put(0, std::min(4, room * 8 - (int)bits.size())); while (bits.size() % 8) bits.push_back(0); for (int k = 0; (int)bits.size() < room * 8; k++) put(k % 2 ? 0x11 : 0xEC, 8);
        // En bloques, cada uno con su corrección, y luego todos entrelazados.
        int n = blocks[v], e = ecc[v], all = Raw(v) / 8, corto = n - all % n, len = all / n - e; std::vector<std::vector<uint8_t>> d(n), r(n); std::vector<uint8_t> gen = Generator(e); size_t at = 0;
        for (int b = 0; b < n; b++) { for (int k = 0; k < len + (b >= corto); k++) { int c = 0; for (int i = 0; i < 8; i++) c = c << 1 | bits[at++]; d[b].push_back(uint8_t(c)); } r[b].assign(size_t(e), 0); for (auto c : d[b]) { uint8_t f = c ^ r[b][0]; r[b].erase(r[b].begin()); r[b].push_back(0); for (int i = 0; i < e; i++) r[b][i] ^= Times(gen[i], f); } }
        std::vector<uint8_t> out; for (int k = 0; k <= len; k++) for (auto& b : d) if (k < (int)b.size()) out.push_back(b[k]); for (int k = 0; k < e; k++) for (auto& b : r) out.push_back(b[k]);
        size = 17 + 4 * v; dark.assign(size_t(size * size), 0); fixed = dark; Frame(v);
        size_t i = 0; for (int right = size - 1; right > 0; right -= 2) { if (right == 6) right = 5; for (int k = 0; k < size; k++) for (int j = 0; j < 2; j++) { int x = right - j, y = (right + 1) & 2 ? k : size - 1 - k; if (fixed[y * size + x]) continue; if (i < out.size() * 8) dark[y * size + x] = char(out[i / 8] >> (7 - i % 8) & 1); i++; } }
        int best = 0; long low = -1; for (int m = 0; m < 8; m++) { Mask(m); Format(m); long p = Ugly(); if (low < 0 || p < low) { low = p; best = m; } Mask(m); } Mask(best); Format(best);
    }
private:
    static int Raw(int v) { int n = (16 * v + 128) * v + 64; if (v > 1) { int a = v / 7 + 2; n -= (25 * a - 10) * a - 55; if (v > 6) n -= 36; } return n; }
    static uint8_t Times(uint8_t a, uint8_t b) { int z = 0; for (int i = 7; i >= 0; i--) z = (z << 1 ^ (z >> 7) * 0x11D) ^ ((b >> i & 1) * a); return uint8_t(z); }
    static std::vector<uint8_t> Generator(int n) { std::vector<uint8_t> g(size_t(n), 0); g[n - 1] = 1; uint8_t root = 1; for (int i = 0; i < n; i++) { for (int j = 0; j < n; j++) { g[j] = Times(g[j], root); if (j + 1 < n) g[j] ^= g[j + 1]; } root = Times(root, 2); } return g; }
    void Set(int x, int y, bool on) { if (x < 0 || y < 0 || x >= size || y >= size) return; dark[y * size + x] = on; fixed[y * size + x] = 1; }
    void Frame(int v) {
        for (int k = 0; k < size; k++) { Set(6, k, k % 2 == 0); Set(k, 6, k % 2 == 0); }
        for (auto c : {std::pair<int, int>{3, 3}, {size - 4, 3}, {3, size - 4}}) for (int y = -4; y <= 4; y++) for (int x = -4; x <= 4; x++) { int d = std::max(std::abs(x), std::abs(y)); Set(c.first + x, c.second + y, d != 2 && d != 4); }
        if (v > 1) { std::vector<int> p{6}; int n = v / 7 + 2, step = (v * 4 + n * 2 + 1) / (n * 2 - 2) * 2; for (int k = n - 2; k >= 0; k--) p.push_back(size - 7 - k * step); for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) if (!((a == 0 && b == 0) || (a == 0 && b == n - 1) || (a == n - 1 && b == 0))) for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) Set(p[a] + x, p[b] + y, std::max(std::abs(x), std::abs(y)) != 1); }
        Format(0); if (v > 6) { int r = v; for (int k = 0; k < 12; k++) r = r << 1 ^ (r >> 11) * 0x1F25; int b = v << 12 | r; for (int k = 0; k < 18; k++) { int p = size - 11 + k % 3, q = k / 3; Set(p, q, b >> k & 1); Set(q, p, b >> k & 1); } }
    }
    void Format(int m) {      // corrección M: sus dos bits son 00
        int r = m; for (int k = 0; k < 10; k++) r = r << 1 ^ (r >> 9) * 0x537; int b = (m << 10 | r) ^ 0x5412; for (int k = 0; k < 6; k++) Set(8, k, b >> k & 1); Set(8, 7, b >> 6 & 1); Set(8, 8, b >> 7 & 1); Set(7, 8, b >> 8 & 1); for (int k = 9; k < 15; k++) Set(14 - k, 8, b >> k & 1);
        for (int k = 0; k < 8; k++) Set(size - 1 - k, 8, b >> k & 1); for (int k = 8; k < 15; k++) Set(8, size - 15 + k, b >> k & 1); Set(8, size - 8, true);
    }
    void Mask(int m) { for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) { if (fixed[y * size + x]) continue; bool f = m == 0 ? (x + y) % 2 == 0 : m == 1 ? y % 2 == 0 : m == 2 ? x % 3 == 0 : m == 3 ? (x + y) % 3 == 0 : m == 4 ? (x / 3 + y / 2) % 2 == 0 : m == 5 ? x * y % 2 + x * y % 3 == 0 : m == 6 ? (x * y % 2 + x * y % 3) % 2 == 0 : ((x + y) % 2 + x * y % 3) % 2 == 0; if (f) dark[y * size + x] ^= 1; } }
    long Ugly() const {      // cuánto se parece a algo que confunda a la cámara: rayas largas, manchas y mucho de un solo color
        long p = 0, on = 0; for (int s = 0; s < 2; s++) for (int a = 0; a < size; a++) for (int b = 1, run = 1; b <= size; b++) { bool same = b < size && (s ? At(a, b) == At(a, b - 1) : At(b, a) == At(b - 1, a)); if (same) run++; else { if (run > 4) p += run - 2; run = 1; } }
        for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) { on += At(x, y); if (x + 1 < size && y + 1 < size && At(x, y) == At(x + 1, y) && At(x, y) == At(x, y + 1) && At(x, y) == At(x + 1, y + 1)) p += 3; } return p + std::labs(on * 20 - long(size) * size * 10) / (long(size) * size) * 10;
    }
};

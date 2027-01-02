// Comprueba un archivo de la galería entero, byte a byte, antes de dárselo a Windows para que lo abra. Son las mismas reglas que servidor/src/formatos.js, trozos.js y «cabe» en deposito.js: si cambian allí, cambian aquí.
// Solo entra lo que genera esta app: JPEG o PNG, MP4 con H.264 y sin sonido, M4A con AAC, y creaciones. Nada detrás del final ni escondido entre medias.
// Sin Windows ni nada de fuera: pruebas/dentro lo comprueba en cualquier equipo.
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
namespace dentro {
struct Bytes { const uint8_t* p; size_t n; uint32_t u8(size_t i) const { return i < n ? p[i] : 0; } uint32_t u16(size_t i) const { return u8(i) << 8 | u8(i + 1); } uint32_t u32(size_t i) const { return u16(i) << 16 | u16(i + 2); } uint64_t u64(size_t i) const { return uint64_t(u32(i)) << 32 | u32(i + 4); } uint32_t le(size_t i) const { return u8(i) | u8(i + 1) << 8 | u8(i + 2) << 16 | u8(i + 3) << 24; }
    bool is(size_t i, const char* t, size_t k = 4) const { return i + k <= n && !memcmp(p + i, t, k); } Bytes sub(size_t i, size_t k) const { return {p + i, k}; } };      // leer fuera da cero, nunca se sale
struct Made { double w = 0, h = 0, secs = 0; };
static constexpr size_t kExtra = 16384, kFill = 32768, kPicture = 4 << 20; static constexpr double kDots = 16e6, kNear = .5;      // lo que puede ocupar lo que no es imagen ni sonido, y lo mayor que puede ser una imagen

static inline bool Jpeg(Bytes b, Made& m) {
    if (b.n < 100 || b.u16(0) != 0xFFD8 || b.u16(b.n - 2) != 0xFFD9) return false; size_t i = 2, extra = 0; bool size = false, data = false;
    for (int k = 0; i + 4 <= b.n && k < 4000; k++) {
        if (b.u8(i) != 0xFF) return false; uint32_t t = b.u8(i + 1); if (t == 0xFF) { if (++extra > kExtra) return false; i++; k--; continue; } if (t == 0xD8 || t == 0xD9 || (t >= 0xD0 && t <= 0xD7) || t <= 1 || (t >= 0xF0 && t <= 0xFD)) return false;
        size_t n = b.u16(i + 2); if (n < 2 || i + 2 + n > b.n || (t >= 0xE0 && (extra += n) > kExtra)) return false; if (t >= 0xC0 && t <= 0xCF && t != 0xC4 && t != 0xC8 && t != 0xCC) { if (size) return false; size = true; m.h = b.u16(i + 5); m.w = b.u16(i + 7); }
        i += 2 + n; if (t != 0xDA) continue; if (!size) return false; data = true;
        for (; i < b.n - 1; i++) { if (b.p[i] != 0xFF) continue; uint32_t q = b.p[i + 1]; if (!q || (q >= 0xD0 && q <= 0xD7)) i++; else if (q != 0xFF) break; }
    }
    return data && i == b.n - 2 && m.w > 0 && m.h > 0 && m.w <= 16384 && m.h <= 16384;
}
static inline bool Png(Bytes b, Made& m) {
    if (b.n < 57 || !b.is(0, "\x89PNG\r\n\x1a\n", 8) || !b.is(12, "IHDR")) return false; m.w = b.u32(16); m.h = b.u32(20); if (m.w < 1 || m.h < 1 || m.w > 16384 || m.h > 16384) return false;
    size_t extra = 0; for (size_t i = 8, k = 0; i + 12 <= b.n && k < 20000; k++) { size_t n = b.u32(i); if (n > b.n || (!b.is(i + 4, "IDAT") && (extra += n) > kExtra)) return false; bool end = b.is(i + 4, "IEND"); i += 12 + n; if (end) return i == b.n; } return false;
}
static inline bool Picture(Bytes b, Made& m) { return b.n <= kPicture && (b.u8(0) == 0x89 ? Png(b, m) : Jpeg(b, m)) && m.w * m.h <= kDots; }

// MP4 y M4A: cajas que encajan una tras otra hasta el final exacto.
struct Film {
    struct Track { double w = 0, h = 0, unit = 0, shown = 0, from = 0; bool cut = false; char kind[4]{}, codec[4]{}; }; Bytes b; Made& m; int video = 0, sound = 0, count = 0, moov = 0, mdat = 0; size_t extra = 0; double unit = 0; bool bad = false; Track only{};
    void Walk(size_t i, size_t end, int level, Track& tr) {
        std::vector<uint32_t> seen;      // dos índices en la misma pista: aquí se miraría uno y el reproductor podría usar el otro
        while (i < end && !bad) {
            if (i + 8 > end || ++count > 4000) { bad = true; return; } uint64_t n = b.u32(i); size_t head = 8; if (n == 1) { n = b.u64(i + 8); head = 16; } else if (!n && !level) n = end - i; if (n < head || n > end - i) { bad = true; return; }
            size_t d = i + head, s = size_t(n) - head; auto is = [&](const char* t) { return b.is(i + 4, t); }; bool walks = is("moov") || is("trak") || is("mdia") || is("minf") || is("stbl");
            if (!level) { if (!i ? !is("ftyp") : !(is("moov") || is("mdat") || is("free") || is("skip") || is("wide") || is("uuid"))) { bad = true; return; } moov += is("moov"); mdat += is("mdat"); }
            else if (!(is("trak") || is("free") || is("skip") || is("udta") || is("sgpd") || is("sbgp") || is("sdtp"))) { uint32_t t = b.u32(i + 4); if (is("co64")) t = 0x7374636F; if (is("stz2")) t = 0x7374737A; if (std::find(seen.begin(), seen.end(), t) != seen.end()) { bad = true; return; } seen.push_back(t); }
            // Las tablas ocupan lo justo para sus filas y todo lo demás, sumado, cabe en muy poco: no queda sitio para llevar otra cosa dentro.
            uint64_t row = is("stts") || is("ctts") || is("co64") ? 8 : is("stsc") ? 12 : is("stss") || is("stco") ? 4 : 0; if (is("stsz")) { if (b.n - d < 12 || s != 12 + (b.u32(d + 4) ? 0 : uint64_t(b.u32(d + 8)) * 4)) { bad = true; return; } } else if (row) { if (s != 8 + b.u32(d + 4) * row) { bad = true; return; } } else if (!is("mdat") && !walks && (extra += s) > kFill) { bad = true; return; }
            if (is("mvhd") && s >= 32) { bool v = b.u8(d) == 1; unit = b.u32(d + (v ? 20 : 12)); double len = v ? double(b.u64(d + 24)) : b.u32(d + 16); m.secs = unit ? len / unit : 0; } if (is("tkhd") && s >= 84) { size_t o = b.u8(d) == 1 ? 88 : 76; if (s >= o + 8) { tr.w = b.u32(d + o) / 65536.; tr.h = b.u32(d + o + 4) / 65536.; } }
            if (is("mdhd") && s >= 24) tr.unit = b.u32(d + (b.u8(d) == 1 ? 20 : 12));
            // La lista de edición dice qué parte se enseña. Solo vale una, a velocidad normal: así lo que mira el filtro es lo mismo que se ve.
            if (is("elst")) { bool v = b.u8(d) == 1; if (tr.cut || b.u8(d) > 1 || s != (v ? 28u : 20u) || b.u32(d + 4) != 1 || b.u32(d + (v ? 24 : 16)) != 65536) { bad = true; return; } tr.cut = true; tr.shown = v ? double(b.u64(d + 8)) : b.u32(d + 8); tr.from = v ? double(b.u64(d + 16)) : b.u32(d + 12); }
            if (is("hdlr") && level == 3 && s >= 12) memcpy(tr.kind, b.p + d + 8, 4); if (is("stsd")) { if (b.n - d < 16 || b.u32(d + 4) != 1) { bad = true; return; } memcpy(tr.codec, b.p + d + 12, 4); }
            if (is("trak")) { Track t; Walk(d, i + size_t(n), level + 1, t); only = t; auto eq = [](const char* a, const char* c) { return !memcmp(a, c, 4); }; if (eq(t.kind, "vide") && (eq(t.codec, "avc1") || eq(t.codec, "avc3"))) { video++; m.w = t.w; m.h = t.h; } else if (eq(t.kind, "soun") && eq(t.codec, "mp4a")) sound++; else bad = true; } else if (walks || is("edts")) Walk(d, i + size_t(n), level + 1, tr);
            i += size_t(n);
        }
    }
};
// El índice de la única pista: dónde está cada muestra, cuánto ocupa, cuándo sale y si se puede empezar por ella.
struct Index {
    static constexpr uint32_t kMost = 50000; struct Box { size_t i = 0, d = 0, end = 0; explicit operator bool() const { return end > 0; } }; Bytes b; std::vector<uint64_t> at; std::vector<uint32_t> size, lasts; std::vector<bool> enter; double unit = 0, secs = 0; Box stsd;
    Box Find(size_t i, size_t end, const char* t) const { while (i + 8 <= end) { uint64_t n = b.u32(i); size_t head = 8; if (n == 1) { n = b.u64(i + 8); head = 16; } else if (!n) n = end - i; if (n < head || n > end - i) break; if (b.is(i + 4, t)) return {i, i + head, i + size_t(n)}; i += size_t(n); } return {}; } Box In(const Box& p, const char* t) const { return p ? Find(p.d, p.end, t) : Box{}; }
    bool Read(Bytes of) {
        b = of; auto trak = In(Find(0, b.n, "moov"), "trak"), mdia = In(trak, "mdia"), stbl = In(In(mdia, "minf"), "stbl"), head = In(mdia, "mdhd"); stsd = In(stbl, "stsd"); auto z = In(stbl, "stsz"), s = In(stbl, "stts"), g = In(stbl, "stsc"), o = In(stbl, "stco"), k = In(stbl, "stss"), x = In(stbl, "ctts"); bool wide = !o; if (wide) o = In(stbl, "co64"); if (!head || !stsd || !z || !s || !g || !o || !In(trak, "tkhd") || !In(mdia, "hdlr")) return false;
        uint32_t n = b.u32(z.d + 8), same = b.u32(z.d + 4); unit = b.u32(head.d + (b.u8(head.d) ? 20 : 12)); if (!n || n > kMost || unit <= 0) return false; for (auto& q : {s, g, o, k, x}) if (q && b.u32(q.d + 4) > n) return false;
        at.assign(n, 0); size.assign(n, same); lasts.assign(n, 0); enter.assign(n, !k); if (!same) for (uint32_t i = 0; i < n; i++) size[i] = b.u32(z.d + 12 + size_t(i) * 4); double all = 0;
        for (uint32_t e = 0, i = 0; e < b.u32(s.d + 4) && i < n; e++) for (uint32_t c = b.u32(s.d + 8 + size_t(e) * 8), d = b.u32(s.d + 12 + size_t(e) * 8); c-- > 0 && i < n;) { lasts[i++] = d; all += d; } secs = all / unit;
        if (x) for (uint32_t e = 0, i = 0; e < b.u32(x.d + 4) && i < n; e++) if (uint32_t c = b.u32(x.d + 8 + size_t(e) * 8)) { if (std::abs(double(int32_t(b.u32(x.d + 12 + size_t(e) * 8)))) > 2 * unit) return false; i += std::min(c, n - i); }      // ninguna imagen sale lejos de su sitio
        if (k) for (uint32_t e = 0; e < b.u32(k.d + 4); e++) { uint32_t i = b.u32(k.d + 8 + size_t(e) * 4); if (i >= 1 && i <= n) enter[i - 1] = true; } uint32_t groups = b.u32(g.d + 4), heaps = b.u32(o.d + 4), i = 0;
        for (uint32_t e = 0; e < groups; e++) { uint32_t each = b.u32(g.d + 12 + size_t(e) * 12); uint64_t to = e + 1 < groups ? b.u32(g.d + 20 + size_t(e) * 12) : uint64_t(heaps) + 1; for (uint64_t c = b.u32(g.d + 8 + size_t(e) * 12); c < to && c <= heaps && i < n; c++) { uint64_t p = wide ? b.u64(o.d + size_t(c) * 8) : b.u32(o.d + 4 + size_t(c) * 4); for (uint32_t q = 0; q < each && i < n; q++) { at[i] = p; if (p > b.n || (p += size[i]) > b.n) return false; i++; } } }
        return i == n && std::find(size.begin(), size.end(), 0u) == size.end();
    }
    // Lo que hay en el archivo y no es ni índice ni muestra: ahí se podría esconder otra cosa.
    double Spare() const { std::vector<std::pair<uint64_t, uint64_t>> r; for (size_t i = 0; i < at.size(); i++) r.push_back({at[i], at[i] + size[i]}); std::sort(r.begin(), r.end()); double seen = 0, all = 0; uint64_t end = 0; for (auto& [p, q] : r) { if (q > std::max(p, end)) seen += double(q - std::max(p, end)); end = std::max(end, q); } for (size_t i = 0;;) { auto m = Find(i, b.n, "mdat"); if (!m) break; all += double(m.end - m.d); i = m.end; } return all - seen; }
    // H.264 por dentro: cada muestra es una fila de piezas. Las de imagen (1 y 5) ocupan lo que haga falta; las demás, lo justo, y el relleno no se admite: ahí cabría cualquier cosa y nadie la vería.
    bool OnlyPicture() const {
        size_t wide = 0; for (size_t i = stsd.i + 102; i + 13 <= stsd.end;) { uint32_t n = b.u32(i); if (n < 8) return false; if (b.is(i + 4, "avcC")) { wide = (b.u8(i + 12) & 3) + 1; break; } i += n; } if (!wide) return false; double left = 16384;
        for (size_t k = 0; k < at.size(); k++) { size_t i = size_t(at[k]), end = i + size[k], rest = 0, pieces = 0; bool picture = false; while (i < end) { if (end - i <= wide || ++pieces > 64) return false; size_t n = 0; for (size_t j = 0; j < wide; j++) n = n << 8 | b.p[i + j]; uint32_t t = b.p[i + wide]; if (!n || t & 128 || n > end - i - wide) return false; t &= 31; if (t == 1 || t == 5) picture = true; else if (t >= 6 && t <= 11) rest += wide + n; else return false; i += wide + n; } if (!picture || (left -= rest > 96 ? double(rest - 96) : 0) < 0) return false; } return true;
    }
    // Que el filtro del servidor pueda verlo por partes: entre dos imágenes por las que se puede empezar no hay más de lo que cabe en una.
    bool Cuts(double most, double bytes) const { double t = 0, w = 0, tu = 0, wu = 0; bool last = false; for (size_t i = 0, from = 0; i < at.size(); i++) { if (enter[i] && i > from) { last = true; tu = t; wu = w; from = i; } t += lasts[i] / unit; w += size[i]; if (t > most || w > bytes) { if (!last) return false; t -= tu; w -= wu; last = false; if (t > most || w > bytes) return false; } } return true; }
};
static inline bool Mp4(Bytes b, Made& m, bool sound) {
    Film f{b, m}; Film::Track none; f.Walk(0, b.n, 0, none); if (f.bad || f.moov != 1 || !f.mdat || m.secs < 0 || m.secs > 86400 || (sound ? f.video || f.sound != 1 : f.video != 1 || f.sound || !(m.w > 0 && m.h > 0))) return false;
    Index x; if (!x.Read(b) || std::abs(x.secs - m.secs) > kNear || (!sound && !x.OnlyPicture()) || x.secs > (sound ? 600 : 182)) return false; if (auto& t = f.only; t.cut && (!(t.from / t.unit <= kNear) || !(std::abs(t.shown / f.unit - x.secs) <= kNear))) return false; return x.Spare() <= 65536 && x.Cuts(sound ? 290 : 55, sound ? 7 << 20 : 8 << 20);
}

static inline bool Utf8(Bytes b) {      // texto bien escrito y sin caracteres de control, salvo tabulador y salto de línea
    for (size_t i = 0; i < b.n;) { uint32_t c = b.p[i]; if (c < 0x80) { if ((c < 32 && c != 9 && c != 10) || c == 127) return false; i++; continue; } int k = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; if (c < 0xC2 || c > 0xF4 || i + k >= b.n) return false; uint32_t v = c & (63 >> k); for (int q = 1; q <= k; q++) { if ((b.p[i + q] & 0xC0) != 0x80) return false; v = v << 6 | (b.p[i + q] & 63); } if ((k == 2 && v < 0x800) || (k == 3 && (v < 0x10000 || v > 0x10FFFF)) || (v >= 0xD800 && v < 0xE000)) return false; i += k + 1; } return true;
}
// Un modelo: lo que dice su cabecera tiene que dar justo lo que ocupa, y cada punto, triángulo, hueso y pose estar donde toca. Las mismas reglas que ReadMesh en malla.cpp.
static inline bool Mesh3D(Bytes b, bool live) {
    if (b.n < (live ? 40u : 16u)) return false; auto real = [&](size_t i) { uint32_t u = b.le(i); float f; memcpy(&f, &u, 4); return f; }; auto within = [&](size_t i, float most) { return std::abs(real(i)) <= most; }; uint32_t v = b.le(8), n = b.le(12), bones = 0, frames = 0; size_t at = 16, poses = 0;
    if (live) { bones = b.le(16); frames = b.le(20); if (bones < 1 || bones > 250 || frames < 2 || frames > 400 || bones * frames > 60000 || !(real(24) >= .05f && real(24) <= 20)) return false; for (size_t i : {28, 32, 36}) if (!(real(i) >= 1e-4f && real(i) <= 1)) return false; poses = size_t(bones) * frames * 12; at = 40; }
    if (v < 3 || v > 150000 || n < 3 || n > 600000 || n % 3 || b.n != at + size_t(v) * 28 + size_t(n) * 4 + (live ? size_t(v) * 8 + poses * 4 : 0)) return false;
    for (uint32_t i = 0; i < v; i++, at += 28) if (!within(at, 1) || !within(at + 4, 1) || !within(at + 8, 1) || !within(at + 16, 1e6f) || !within(at + 20, 1e6f)) return false; for (uint32_t i = 0; i < n; i++, at += 4) if (b.le(at) >= v) return false; if (!live) return true;
    for (uint32_t i = 0; i < v; i++, at += 8) for (int k = 0; k < 4; k++) if (b.u8(at + k) >= bones) return false; for (size_t i = 0; i < poses; i++, at += 4) if (!within(at, 1e4f)) return false; return true;
}
static inline bool Crea(Bytes b) {      // la descripción y, detrás, sus imágenes y modelos; lo que dice cada capa lo mira después ParseCreation
    if (b.n < 16 || !b.is(0, "LWCREA1\n", 8)) return false; size_t n = b.le(8); if (!n || n > 1 << 20 || 12 + n > b.n || !Utf8(b.sub(12, n))) return false; int layers = 0;
    for (size_t i = 12, end = 12 + n; i < end;) { size_t e = i, w = 0; while (e < end && b.p[e] != '\n') e++; if (e == i) { i++; continue; } while (i + w < e && b.p[i + w] != '\t') { uint8_t c = b.p[i + w]; if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false; w++; } if (w < 2 || w > 20 || (!layers && !(w == 4 && b.is(i, "base"))) || ++layers > 128) return false; i = e + 1; } if (!layers) return false;
    for (size_t i = 12 + n, k = 0; i < b.n; k++) { if (k >= 48 || b.n - i < 4) return false; size_t m = b.le(i); i += 4; if (!m || m > b.n - i) return false; auto q = b.sub(i, m); Made z; bool one = q.is(0, "LWMESH1\n", 8), two = q.is(0, "LWMESH2\n", 8); if (one || two ? !Mesh3D(q, two) : !Picture(q, z)) return false; i += m; } return true;
}
enum Kind { PICTURE, VIDEO, SONG, CREATION };
static inline bool Good(const void* p, size_t n, Kind k, Made& m) { Bytes b{(const uint8_t*)p, n}; return k == PICTURE ? Picture(b, m) : k == VIDEO ? Mp4(b, m, false) : k == SONG ? Mp4(b, m, true) : Crea(b); }
}

// Lector de vídeo propio para H.264, el formato de casi todos los vídeos: abre el MP4 y le da cada imagen a la gráfica en el mismo
// hilo que dibuja. El de Windows reparte ese trabajo entre cinco o seis hilos, y despertarlos cuesta más que descodificar.
// Entiende MP4 y MOV, enteros o troceados. Si algo no encaja, el vídeo va por el lector general de Windows, como siempre.
#pragma once
#include <dxva.h>
#include <array>
#define D3DERR_WASSTILLDRAWING_ HRESULT(0x8876021C)
// Lee bits sueltos de una cabecera, saltando los bytes de relleno del formato.
struct Bits {
    std::vector<BYTE> d; size_t at = 0; bool bad = false;
    Bits(const BYTE* p, size_t n) { d.reserve(n); for (size_t i = 0; i < n; i++) { if (i + 2 < n && !p[i] && !p[i + 1] && p[i + 2] == 3) { d.push_back(0); d.push_back(0); i += 2; } else d.push_back(p[i]); } }
    UINT u(int n) { UINT v = 0; while (n--) { if (at >= d.size() * 8) { bad = true; return 0; } v = v << 1 | (d[at >> 3] >> (7 - (at & 7)) & 1); at++; } return v; }
    UINT ue() { int z = 0; while (!u(1)) if (bad || ++z > 31) { bad = true; return 0; } return z ? (1u << z) - 1 + u(z) : 0; }
    int se() { UINT k = ue(); return k & 1 ? int((k + 1) / 2) : -int(k / 2); }
    bool more() { size_t e = d.size(); while (e && !d[e - 1]) e--; if (!e) return false; int b = 0; while (!(d[e - 1] >> b & 1)) b++; return at < (e - 1) * 8 + 7 - b; }
};

// H.264 directamente con el circuito de vídeo de la gráfica. Aquí solo se leen las cabeceras y se lleva la cuenta de qué imágenes
// sirven de referencia; descodificar lo hace ella. El resultado es exacto al bit, igual que el de cualquier otro descodificador.
// Lo que no se entiende (entrelazado, 10 bits, 4:2:2, saltos en la cuenta) se deja al lector general.
struct Avc {
    struct Sps { bool ok = false; int profile = 0, level = 0, fnBits = 4, pocType = 0, pocBits = 4, refs = 0, w = 0, h = 0, cl = 0, cr = 0, ct = 0, cb = 0, matrix = 2; bool always0 = false, dir8 = false, full = false, gaps = false; int offNonRef = 0, offTopBot = 0; std::vector<int> offs; BYTE m4[6][16], m8[2][64]; bool lists = false; } sps[32];
    struct Pps { bool ok = false; int sps = 0, l0 = 0, l1 = 0, bipred = 0, qp = 0, qs = 0, cqp = 0, cqp2 = 0; bool cabac = false, bottom = false, weighted = false, deblock = false, constrained = false, redundant = false, t8 = false, lists = false; BYTE m4[6][16], m8[2][64]; } pps[256];
    struct Frame { bool ref = false, lng = false, wait = false; int num = 0, longIdx = 0, top = 0, bot = 0; LONGLONG pts = 0; };
    struct Head { int type = 0, ref = 0, first = 0, slice = 0, pps = 0, num = 0, lsb = 0, dbot = 0, d0 = 0, d1 = 0; bool idr = false, adaptive = false, longRef = false; std::vector<std::array<int, 3>> ops; };
    Com<ID3D11VideoDevice> vd; Com<ID3D11VideoContext> vc; Com<ID3D11VideoDecoder> dec; Com<ID3D11Texture2D> tex; std::vector<Com<ID3D11VideoDecoderOutputView>> views; std::vector<Frame> pool; int shown = -1, active = -1, last = 0; Sps live;      // live: con qué medidas se reservó la memoria
    UINT report = 0;
    int prevMsb = 0, prevLsb = 0, prevNum = 0, prevOff = 0; bool prev5 = false; const wchar_t* why = L"";
    bool No(const wchar_t* w) { why = w; return false; }

    static void Default(BYTE m4[6][16], BYTE m8[2][64], int i) {
        static const BYTE a[16] = {6, 13, 13, 20, 20, 20, 28, 28, 28, 28, 32, 32, 32, 37, 37, 42}, b[16] = {10, 14, 14, 20, 20, 20, 24, 24, 24, 24, 27, 27, 27, 30, 30, 34};
        static const BYTE c[64] = {6, 10, 10, 13, 11, 13, 16, 16, 16, 16, 18, 18, 18, 18, 18, 23, 23, 23, 23, 23, 23, 25, 25, 25, 25, 25, 25, 25, 27, 27, 27, 27, 27, 27, 27, 27, 29, 29, 29, 29, 29, 29, 29, 31, 31, 31, 31, 31, 31, 33, 33, 33, 33, 33, 36, 36, 36, 36, 38, 38, 38, 40, 40, 42};
        static const BYTE d[64] = {9, 13, 13, 15, 13, 15, 17, 17, 17, 17, 19, 19, 19, 19, 19, 21, 21, 21, 21, 21, 21, 22, 22, 22, 22, 22, 22, 22, 24, 24, 24, 24, 24, 24, 24, 24, 25, 25, 25, 25, 25, 25, 25, 27, 27, 27, 27, 27, 27, 28, 28, 28, 28, 28, 30, 30, 30, 30, 32, 32, 32, 33, 33, 35};
        if (i < 6) memcpy(m4[i], i < 3 ? a : b, 16); else memcpy(m8[i - 6], i == 6 ? c : d, 64);
    }
    // back: de dónde se copia lo que no viene escrito (las tablas del SPS, o las de fábrica si es nulo)
    static void Lists(Bits& b, int n, BYTE m4[6][16], BYTE m8[2][64], const Sps* back) {
        for (int i = 0; i < 8; i++) {
            auto fall = [&] { if (i == 0 || i == 3 || i >= 6) { if (back) { if (i < 6) memcpy(m4[i], back->m4[i], 16); else memcpy(m8[i - 6], back->m8[i - 6], 64); } else Default(m4, m8, i); } else memcpy(m4[i], m4[i - 1], 16); };
            if (i >= n || !b.u(1)) { fall(); continue; } BYTE* to = i < 6 ? m4[i] : m8[i - 6]; int size = i < 6 ? 16 : 64, last = 8, next = 8; bool def = false;
            for (int j = 0; j < size && !b.bad; j++) { if (next) { next = (last + b.se() + 256) & 255; def = !j && !next; } to[j] = BYTE(next ? next : last); last = to[j]; } if (def) Default(m4, m8, i);
        }
    }
    bool ReadSps(const BYTE* p, size_t n) {
        Bits b(p, n); Sps s; s.profile = b.u(8); b.u(8); s.level = b.u(8); UINT id = b.ue(); if (id > 31) return No(L"SPS"); memset(s.m4, 16, sizeof s.m4); memset(s.m8, 16, sizeof s.m8);
        if (s.profile == 100 || s.profile == 110 || s.profile == 122 || s.profile == 244 || s.profile == 44 || s.profile == 118 || s.profile == 128) { if (b.ue() != 1) return No(L"no es 4:2:0"); if (b.ue() || b.ue()) return No(L"más de 8 bits"); if (b.u(1)) return No(L"sin pérdida"); if (b.u(1)) { s.lists = true; Lists(b, 8, s.m4, s.m8, nullptr); } }
        s.fnBits = b.ue() + 4; s.pocType = b.ue(); if (!s.pocType) s.pocBits = b.ue() + 4; else if (s.pocType == 1) { s.always0 = b.u(1); s.offNonRef = b.se(); s.offTopBot = b.se(); UINT k = b.ue(); if (k > 255) return No(L"SPS"); while (k--) s.offs.push_back(b.se()); } else if (UINT(s.pocType) > 2) return No(L"SPS");
        s.refs = b.ue(); s.gaps = b.u(1); s.w = (b.ue() + 1) * 16; s.h = (b.ue() + 1) * 16; if (!b.u(1)) return No(L"entrelazado"); s.dir8 = b.u(1); if (b.u(1)) { s.cl = b.ue() * 2; s.cr = b.ue() * 2; s.ct = b.ue() * 2; s.cb = b.ue() * 2; }
        if (b.u(1)) { if (b.u(1) && b.u(8) == 255) b.u(32); if (b.u(1)) b.u(1); if (b.u(1)) { b.u(3); s.full = b.u(1); if (b.u(1)) { b.u(16); s.matrix = b.u(8); } } }
        if (b.bad || s.fnBits < 4 || (!s.pocType && s.pocBits < 4) || s.refs < 0 || s.w <= 0 || s.h <= 0 || UINT(s.cl) >= UINT(s.w) || UINT(s.cr) >= UINT(s.w) || UINT(s.ct) >= UINT(s.h) || UINT(s.cb) >= UINT(s.h) || s.fnBits > 16 || s.pocBits > 16 || s.refs > 16 || s.w > 4096 || s.h > 4096 || s.cl + s.cr >= s.w || s.ct + s.cb >= s.h) return No(L"SPS"); s.ok = true; sps[id] = s; return true;
    }
    bool ReadPps(const BYTE* p, size_t n) {
        Bits b(p, n); Pps s; UINT id = b.ue(), si = b.ue(); if (id > 255 || si > 31 || !sps[si].ok) return No(L"PPS"); s.sps = si; s.cabac = b.u(1); s.bottom = b.u(1); if (b.ue()) return No(L"grupos de bloques"); s.l0 = b.ue(); s.l1 = b.ue(); s.weighted = b.u(1); s.bipred = b.u(2); s.qp = b.se(); s.qs = b.se(); s.cqp = s.cqp2 = b.se(); s.deblock = b.u(1); s.constrained = b.u(1); s.redundant = b.u(1);
        memcpy(s.m4, sps[si].m4, sizeof s.m4); memcpy(s.m8, sps[si].m8, sizeof s.m8); if (b.more()) { s.t8 = b.u(1); if (b.u(1)) Lists(b, 6 + (s.t8 ? 2 : 0), s.m4, s.m8, sps[si].lists ? &sps[si] : nullptr); s.cqp2 = b.se(); } if (b.bad || UINT(s.l0) > 31 || UINT(s.l1) > 31 || s.bipred > 2 || s.qp < -26 || s.qp > 25 || s.qs < -26 || s.qs > 25 || s.cqp < -12 || s.cqp > 12 || s.cqp2 < -12 || s.cqp2 > 12) return No(L"PPS"); s.ok = true; pps[id] = s; return true;
    }
    bool ReadHead(const BYTE* p, size_t n, Head& h) {
        Bits b(p + 1, std::min<size_t>(n - 1, 600)); h.ref = p[0] >> 5 & 3; h.idr = (p[0] & 31) == 5; h.first = b.ue(); h.slice = b.ue() % 5; UINT which = b.ue(); if (which > 255 || !pps[which].ok) return No(L"imagen sin PPS"); h.pps = int(which); auto& q = pps[h.pps]; auto& s = sps[q.sps];
        h.num = b.u(s.fnBits); if (h.idr) b.ue(); if (!s.pocType) { h.lsb = b.u(s.pocBits); if (q.bottom) h.dbot = b.se(); } else if (s.pocType == 1 && !s.always0) { h.d0 = b.se(); if (q.bottom) h.d1 = b.se(); } if (q.redundant && b.ue()) return No(L"imagen repetida");
        if (h.slice > 2) return No(L"tipo de imagen"); int l0 = q.l0 + 1, l1 = q.l1 + 1; if (h.slice == 1) b.u(1); if (h.slice != 2 && b.u(1)) { l0 = b.ue() + 1; if (h.slice == 1) l1 = b.ue() + 1; } if (l0 > 32 || l1 > 32) return No(L"referencias");
        for (int l = 0; l < (h.slice == 2 ? 0 : h.slice == 1 ? 2 : 1); l++) if (b.u(1)) for (int k = 0; k < 70; k++) { UINT op = b.ue(); if (op == 3 || b.bad) break; b.ue(); }
        if ((q.weighted && h.slice == 0) || (q.bipred == 1 && h.slice == 1)) { b.ue(); b.ue(); for (int l = 0; l < (h.slice == 1 ? 2 : 1); l++) for (int i = 0; i < (l ? l1 : l0); i++) { if (b.u(1)) { b.se(); b.se(); } if (b.u(1)) for (int k = 0; k < 4; k++) b.se(); } }
        if (h.ref) { if (h.idr) { b.u(1); h.longRef = b.u(1); } else if ((h.adaptive = b.u(1))) for (int k = 0; k < 66; k++) { int op = b.ue(), x = 0, y = 0; if (!op || b.bad) break; if (op == 1 || op == 3) x = b.ue(); if (op == 2) x = b.ue(); if (op == 3 || op == 6) y = b.ue(); if (op == 4) x = b.ue(); if (op > 6) return No(L"orden de memoria"); h.ops.push_back({op, x, y}); } }
        return b.bad ? No(L"cabecera de imagen") : true;
    }

    bool Start(ID3D11Device* dev, ID3D11DeviceContext* ctx, int id, int waiting) {
        auto& s = sps[id]; if (!s.ok || FAILED(dev->QueryInterface(vd.put())) || FAILED(ctx->QueryInterface(vc.put()))) return No(L"la gráfica no descodifica");
        static const GUID kMode = {0x1b81be68, 0xa0c7, 0x11d3, {0xb9, 0x84, 0x00, 0xc0, 0x4f, 0x2e, 0x73, 0xc5}}; D3D11_VIDEO_DECODER_DESC d{kMode, UINT(s.w), UINT(s.h), DXGI_FORMAT_NV12}; UINT n = 0; D3D11_VIDEO_DECODER_CONFIG c{}; bool ok = false;
        if (FAILED(vd->GetVideoDecoderConfigCount(&d, &n))) return No(L"la gráfica no descodifica"); for (UINT i = 0; i < n && !ok; i++) ok = SUCCEEDED(vd->GetVideoDecoderConfig(&d, i, &c)) && c.ConfigBitstreamRaw == 2; if (!ok || FAILED(vd->CreateVideoDecoder(&d, &c, dec.put()))) return No(L"la gráfica no descodifica");
        UINT count = UINT(std::max(1, s.refs) + waiting + 3); if (UINT64(count) * s.w * s.h * 3 / 2 > 420u << 20) return No(L"memoria de vídeo"); D3D11_TEXTURE2D_DESC t{UINT(s.w), UINT(s.h), 1, count, DXGI_FORMAT_NV12, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_DECODER | D3D11_BIND_SHADER_RESOURCE}; if (FAILED(dev->CreateTexture2D(&t, nullptr, tex.put()))) return No(L"memoria de vídeo");
        live = s; pool.assign(count, {}); views.resize(count); for (UINT i = 0; i < count; i++) { D3D11_VIDEO_DECODER_OUTPUT_VIEW_DESC v{kMode, D3D11_VDOV_DIMENSION_TEXTURE2D}; v.Texture2D.ArraySlice = i; if (FAILED(vd->CreateVideoDecoderOutputView(tex, &v, views[i].put()))) return No(L"memoria de vídeo"); } active = id; return true;
    }
    void Poc(const Head& h, const Sps& s, int& top, int& bot) {
        if (!s.pocType) { if (h.idr) prevMsb = prevLsb = 0; else if (prev5) { prevMsb = 0; } int max = 1 << s.pocBits, msb = h.lsb < prevLsb && prevLsb - h.lsb >= max / 2 ? prevMsb + max : h.lsb > prevLsb && h.lsb - prevLsb > max / 2 ? prevMsb - max : prevMsb; top = msb + h.lsb; bot = top + h.dbot; if (h.ref) { prevMsb = msb; prevLsb = h.lsb; } return; }
        int max = 1 << s.fnBits, off = h.idr ? 0 : (prev5 ? 0 : prevOff) + ((prev5 ? 0 : prevNum) > h.num ? max : 0);
        if (s.pocType == 2) { top = bot = h.idr ? 0 : 2 * (off + h.num) - (h.ref ? 0 : 1); }
        else { int n = (int)s.offs.size(), abs = n ? off + h.num : 0; if (!h.ref && abs > 0) abs--; int all = 0, e = 0; for (int v : s.offs) all += v; if (abs > 0) { int cyc = (abs - 1) / n, in = (abs - 1) % n; e = cyc * all; for (int i = 0; i <= in; i++) e += s.offs[i]; } if (!h.ref) e += s.offNonRef; top = e + h.d0; bot = top + s.offTopBot + h.d1; }
        prevOff = off;
    }
    // Descodifica una imagen completa. nal: sus trozos, sin marca de inicio.
    bool Decode(const std::vector<std::pair<const BYTE*, UINT>>& nal, LONGLONG pts) {
        Head h; if (nal.empty() || !ReadHead(nal[0].first, nal[0].second, h)) return false; auto& q = pps[h.pps]; auto& s = sps[q.sps]; if (q.sps != active || s.w != live.w || s.h != live.h || s.refs > live.refs) return No(L"cambia de formato"); int max = 1 << s.fnBits;
        if (!h.idr && h.num != prevNum && h.num != (prevNum + 1) % max) return No(L"salto en la cuenta"); if (h.idr) for (auto& f : pool) f.ref = false;
        int cur = -1; for (int k = 1; k <= (int)pool.size() && cur < 0; k++) if (int i = (last + k) % (int)pool.size(); !pool[i].ref && !pool[i].wait && i != shown) cur = i; last = cur;      // la que lleva más tiempo libre: la gráfica ya ha acabado con ella
        if (cur < 0) return No(L"sin sitio"); int top = 0, bot = 0; Poc(h, s, top, bot);
        DXVA_PicParams_H264 pp{}; pp.wFrameWidthInMbsMinus1 = USHORT(s.w / 16 - 1); pp.wFrameHeightInMbsMinus1 = USHORT(s.h / 16 - 1); pp.CurrPic.bPicEntry = UCHAR(cur); pp.num_ref_frames = UCHAR(s.refs); pp.chroma_format_idc = 1; pp.RefPicFlag = h.ref != 0; pp.constrained_intra_pred_flag = q.constrained; pp.weighted_pred_flag = q.weighted; pp.weighted_bipred_idc = USHORT(q.bipred); pp.MbsConsecutiveFlag = 1; pp.frame_mbs_only_flag = 1; pp.transform_8x8_mode_flag = q.t8; pp.MinLumaBipredSize8x8Flag = s.level >= 31; bool intra = h.slice == 2; for (size_t i = 1; i < nal.size() && intra; i++) { Bits b(nal[i].first + 1, std::min<size_t>(nal[i].second - 1, 16)); b.ue(); intra = b.ue() % 5 == 2; } pp.IntraPicFlag = intra;
        pp.Reserved16Bits = 3; pp.StatusReportFeedbackNumber = ++report ? report : ++report; pp.CurrFieldOrderCnt[0] = top; pp.CurrFieldOrderCnt[1] = bot; int n = 0; for (int i = 0; i < 16; i++) pp.RefFrameList[i].bPicEntry = 0xFF;
        for (int i = 0; i < (int)pool.size() && n < 16; i++) if (auto& f = pool[i]; f.ref) { pp.RefFrameList[n].bPicEntry = UCHAR(i | (f.lng ? 0x80 : 0)); pp.FieldOrderCntList[n][0] = f.top; pp.FieldOrderCntList[n][1] = f.bot; pp.FrameNumList[n] = USHORT(f.lng ? f.longIdx : f.num); pp.UsedForReferenceFlags |= 3u << (n * 2); n++; } if (n > std::max(1, s.refs)) return No(L"referencias");
        pp.pic_init_qs_minus26 = CHAR(q.qs); pp.chroma_qp_index_offset = CHAR(q.cqp); pp.second_chroma_qp_index_offset = CHAR(q.cqp2); pp.ContinuationFlag = 1; pp.pic_init_qp_minus26 = CHAR(q.qp); pp.num_ref_idx_l0_active_minus1 = UCHAR(q.l0); pp.num_ref_idx_l1_active_minus1 = UCHAR(q.l1); pp.frame_num = USHORT(h.num); pp.log2_max_frame_num_minus4 = UCHAR(s.fnBits - 4); pp.pic_order_cnt_type = UCHAR(s.pocType); pp.log2_max_pic_order_cnt_lsb_minus4 = UCHAR(s.pocType ? 0 : s.pocBits - 4); pp.delta_pic_order_always_zero_flag = s.always0; pp.direct_8x8_inference_flag = s.dir8; pp.entropy_coding_mode_flag = q.cabac; pp.pic_order_present_flag = q.bottom; pp.deblocking_filter_control_present_flag = q.deblock; pp.redundant_pic_cnt_present_flag = q.redundant;
        DXVA_Qmatrix_H264 qm; memcpy(qm.bScalingLists4x4, q.m4, sizeof q.m4); memcpy(qm.bScalingLists8x8, q.m8, sizeof q.m8);
        HRESULT hr = E_PENDING; for (int k = 0; k < 200 && (hr == E_PENDING || hr == D3DERR_WASSTILLDRAWING_); k++) { hr = vc->DecoderBeginFrame(dec, views[cur], 0, nullptr); if (hr == E_PENDING || hr == D3DERR_WASSTILLDRAWING_) Sleep(1); } if (FAILED(hr)) return No(L"empezar imagen");
        auto put = [&](D3D11_VIDEO_DECODER_BUFFER_TYPE t, const void* p, UINT size) { void* to; UINT room; if (FAILED(vc->GetDecoderBuffer(dec, t, &room, &to))) return false; bool ok = room >= size; if (ok) memcpy(to, p, size); vc->ReleaseDecoderBuffer(dec, t); return ok; };
        std::vector<DXVA_Slice_H264_Short> cut; bool ok = put(D3D11_VIDEO_DECODER_BUFFER_PICTURE_PARAMETERS, &pp, sizeof pp) && put(D3D11_VIDEO_DECODER_BUFFER_INVERSE_QUANTIZATION_MATRIX, &qm, sizeof qm); UINT at = 0, room = 0; BYTE* to = nullptr;
        if (ok && SUCCEEDED(vc->GetDecoderBuffer(dec, D3D11_VIDEO_DECODER_BUFFER_BITSTREAM, &room, (void**)&to))) { for (auto& [p, size] : nal) { if (at + size + 3 + 128 > room) { ok = false; break; } cut.push_back({at, size + 3, 0}); to[at] = to[at + 1] = 0; to[at + 2] = 1; memcpy(to + at + 3, p, size); at += size + 3; } UINT pad = std::min((128 - (at & 127)) & 127, room - at); memset(to + at, 0, pad); if (!cut.empty()) cut.back().SliceBytesInBuffer += pad; at += pad; vc->ReleaseDecoderBuffer(dec, D3D11_VIDEO_DECODER_BUFFER_BITSTREAM); } else ok = false;
        ok = ok && put(D3D11_VIDEO_DECODER_BUFFER_SLICE_CONTROL, cut.data(), UINT(cut.size() * sizeof cut[0])); D3D11_VIDEO_DECODER_BUFFER_DESC bd[4]{}; bd[0].BufferType = D3D11_VIDEO_DECODER_BUFFER_PICTURE_PARAMETERS; bd[0].DataSize = sizeof pp; bd[1].BufferType = D3D11_VIDEO_DECODER_BUFFER_INVERSE_QUANTIZATION_MATRIX; bd[1].DataSize = sizeof qm; bd[2].BufferType = D3D11_VIDEO_DECODER_BUFFER_SLICE_CONTROL; bd[2].DataSize = UINT(cut.size() * sizeof cut[0]); bd[3].BufferType = D3D11_VIDEO_DECODER_BUFFER_BITSTREAM; bd[3].DataSize = at;
        ok = ok && SUCCEEDED(vc->SubmitDecoderBuffers(dec, 4, bd)); ok = SUCCEEDED(vc->DecoderEndFrame(dec)) && ok; if (!ok) return No(L"enviar imagen");
        // Qué imágenes siguen sirviendo de referencia a partir de ahora
        auto& me = pool[cur]; me = {}; me.wait = true; me.pts = pts; me.num = h.num; me.top = top; me.bot = bot; prev5 = false;
        if (h.ref) {
            if (h.idr) { me.lng = h.longRef; me.longIdx = 0; }
            else if (h.adaptive) for (auto& [op, x, y] : h.ops) {
                auto wrap = [&](const Frame& f) { return f.num > h.num ? f.num - max : f.num; };
                if (op == 1) { for (auto& f : pool) if (f.ref && !f.lng && wrap(f) == h.num - x - 1) f.ref = false; } else if (op == 2) { for (auto& f : pool) if (f.ref && f.lng && f.longIdx == x) f.ref = false; }
                else if (op == 3) { for (auto& f : pool) if (f.ref && f.lng && f.longIdx == y) f.ref = false; for (auto& f : pool) if (f.ref && !f.lng && wrap(f) == h.num - x - 1) { f.lng = true; f.longIdx = y; } }
                else if (op == 4) { for (auto& f : pool) if (f.ref && f.lng && f.longIdx >= x) f.ref = false; } else if (op == 5) { for (auto& f : pool) f.ref = false; prev5 = true; int low = std::min(me.top, me.bot); me.top -= low; me.bot -= low; me.num = 0; prevMsb = 0; prevLsb = me.top; }
                else if (op == 6) { for (auto& f : pool) if (f.ref && f.lng && f.longIdx == y) f.ref = false; me.lng = true; me.longIdx = y; } }
            else { int have = 0, old = -1; for (int i = 0; i < (int)pool.size(); i++) if (pool[i].ref) { have++; if (pool[i].lng) continue; auto w = [&](int k) { return pool[k].num > h.num ? pool[k].num - max : pool[k].num; }; if (old < 0 || w(i) < w(old)) old = i; } if (have >= std::max(1, s.refs)) { if (old < 0) return No(L"referencias"); pool[old].ref = false; } }
            me.ref = true; }
        prevNum = prev5 ? 0 : h.num; if (prev5) prevOff = 0; return true;
    }
};

struct Reel {
    struct Shot { LONGLONG at; UINT size; UINT time; int shift; bool key; };      // dónde está, cuánto ocupa, cuándo se enseña
    HANDLE file = INVALID_HANDLE_VALUE; std::vector<Shot> shots; std::vector<BYTE> head, buf; size_t next = 0, had = 0; LONGLONG from = 0; UINT scale = 1, w = 0, h = 0, turn = 0, prefix = 4; bool hevc = false; double length = 0, fps = 30; Avc avc; std::vector<LONGLONG> order; std::vector<char> passed; size_t due = 0; int step = 1, aim = 0;      // aim: cuántas faltan para la siguiente que se enseña; step: cada cuántas imágenes se enseña una; passed: las que se han dejado sin descodificar
    ~Reel() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
    static UINT B4(const BYTE* p) { return UINT(p[0]) << 24 | UINT(p[1]) << 16 | UINT(p[2]) << 8 | p[3]; }
    static ULONGLONG B8(const BYTE* p) { return ULONGLONG(B4(p)) << 32 | B4(p + 4); }
    bool Read(LONGLONG at, void* to, UINT n) { OVERLAPPED o{}; o.Offset = DWORD(at); o.OffsetHigh = DWORD(at >> 32); DWORD got = 0; return ReadFile(file, to, n, &got, &o) && got == n; }

    struct Box { const BYTE *p = nullptr, *e = nullptr; explicit operator bool() const { return p != nullptr; } size_t n() const { return e - p; } };
    static bool Step(Box& in, Box& out, UINT& tag) { if (in.n() < 8) return false; ULONGLONG s = B4(in.p); UINT hd = 8; tag = B4(in.p + 4); if (s == 1) { if (in.n() < 16) return false; s = B8(in.p + 8); hd = 16; } if (!s) s = in.n(); if (s < hd || s > in.n()) return false; out = {in.p + hd, in.p + s}; in.p += s; return true; }
    static Box Find(Box in, const char* name) { Box b; UINT t; while (Step(in, b, t)) if (t == B4((const BYTE*)name)) return b; return {}; }

    // Descripción del vídeo tal como la quiere el descodificador: SPS y PPS con su marca de inicio.
    bool Setup(Box d) {
        auto add = [&](const BYTE* p, UINT n) { static const BYTE mark[] = {0, 0, 0, 1}; head.insert(head.end(), mark, mark + 4); head.insert(head.end(), p, p + n); };
        if (!hevc) { if (d.n() < 7) return false; prefix = (d.p[4] & 3) + 1; const BYTE* p = d.p + 5; for (int pass = 0; pass < 2; pass++) { if (p >= d.e) return false; int n = pass ? *p : *p & 31; p++; while (n--) { if (d.e - p < 2) return false; UINT k = p[0] << 8 | p[1]; p += 2; if (UINT(d.e - p) < k) return false; add(p, k); p += k; } } return !head.empty(); }
        if (d.n() < 23) return false; prefix = (d.p[21] & 3) + 1; int sets = d.p[22]; const BYTE* p = d.p + 23; while (sets--) { if (d.e - p < 3) return false; int n = p[1] << 8 | p[2]; p += 3; while (n--) { if (d.e - p < 2) return false; UINT k = p[0] << 8 | p[1]; p += 2; if (UINT(d.e - p) < k) return false; add(p, k); p += k; } } return !head.empty();
    }
    bool Tables(Box st) {      // tablas de un MP4 normal
        Box sz = Find(st, "stsz"), sc = Find(st, "stsc"), co = Find(st, "stco"), c8 = Find(st, "co64"), ts = Find(st, "stts"), ct = Find(st, "ctts"), ss = Find(st, "stss"); if (!sz || sz.n() < 12) return false; UINT one = B4(sz.p + 4), n = B4(sz.p + 8); if (!n) return true; if (n > 2000000 || (!one && sz.n() < 12 + size_t(n) * 4) || !sc || sc.n() < 8 || !ts || ts.n() < 8 || !(co || c8)) return false;
        shots.resize(n); for (UINT i = 0; i < n; i++) shots[i] = {0, one ? one : B4(sz.p + 12 + i * 4), 0, 0, !ss};
        Box ch = co ? co : c8; if (ch.n() < 8) return false; UINT each = co ? 4 : 8, chunks = B4(ch.p + 4), runs = B4(sc.p + 4); if (ch.n() < 8 + size_t(chunks) * each || sc.n() < 8 + size_t(runs) * 12) return false; UINT i = 0;
        for (UINT r = 0; r < runs; r++) { UINT a = B4(sc.p + 8 + r * 12), k = B4(sc.p + 12 + r * 12), z = r + 1 < runs ? B4(sc.p + 20 + r * 12) : chunks + 1; if (!a || !k || z < a || z > chunks + 1) return false; for (UINT c = a; c < z && i < n; c++) { LONGLONG at = co ? B4(ch.p + 8 + (c - 1) * 4) : LONGLONG(B8(ch.p + 8 + (c - 1) * 8)); for (UINT j = 0; j < k && i < n; j++) { shots[i].at = at; at += shots[i++].size; } } } if (i < n) return false;
        UINT t = 0; i = 0; UINT m = B4(ts.p + 4); if (ts.n() < 8 + size_t(m) * 8) return false; for (UINT r = 0; r < m; r++) for (UINT c = B4(ts.p + 8 + r * 8), d = B4(ts.p + 12 + r * 8); c-- && i < n; t += d) shots[i++].time = t; had = t;
        if (ct && ct.n() >= 8) { m = B4(ct.p + 4); if (ct.n() < 8 + size_t(m) * 8) return false; i = 0; for (UINT r = 0; r < m; r++) for (UINT c = B4(ct.p + 8 + r * 8); c-- && i < n;) shots[i++].shift = int(B4(ct.p + 12 + r * 8)); }
        if (ss && ss.n() >= 8) { m = B4(ss.p + 4); if (ss.n() < 8 + size_t(m) * 4) return false; for (UINT r = 0; r < m; r++) if (UINT k = B4(ss.p + 8 + r * 4); k && k <= n) shots[k - 1].key = true; } return true;
    }
    bool Piece(Box mf, LONGLONG at, UINT track, const UINT def[3]) {      // un trozo de un MP4 troceado
        Box in = mf, tf; UINT tag; while (Step(in, tf, tag)) { if (tag != B4((const BYTE*)"traf")) continue;
            Box hd = Find(tf, "tfhd"), dt = Find(tf, "tfdt"); if (!hd || hd.n() < 8 || B4(hd.p + 4) != track) continue; UINT fl = B4(hd.p) & 0xFFFFFF, off = 8; LONGLONG where = at; UINT d = def[0], s = def[1], g = def[2]; auto left = [&](UINT n) { return hd.n() >= off + n; };
            if (fl & 1) { if (!left(8)) return false; where = LONGLONG(B8(hd.p + off)); off += 8; } if (fl & 2) off += 4; if (fl & 8) { if (!left(4)) return false; d = B4(hd.p + off); off += 4; } if (fl & 16) { if (!left(4)) return false; s = B4(hd.p + off); off += 4; } if (fl & 32) { if (!left(4)) return false; g = B4(hd.p + off); }
            UINT t = dt && dt.n() >= 8 ? dt.p[0] ? dt.n() >= 12 ? UINT(B8(dt.p + 4)) : 0 : B4(dt.p + 4) : UINT(had); Box r2 = tf, r; LONGLONG pos = where;
            while (Step(r2, r, tag)) { if (tag != B4((const BYTE*)"trun") || r.n() < 8) continue; UINT f = B4(r.p) & 0xFFFFFF, n = B4(r.p + 4), o = 8, first = g; if (f & 1) { if (r.n() < o + 4) return false; pos = where + int(B4(r.p + o)); o += 4; } if (f & 4) { if (r.n() < o + 4) return false; first = B4(r.p + o); o += 4; }
                UINT each = ((f >> 8 & 1) + (f >> 9 & 1) + (f >> 10 & 1) + (f >> 11 & 1)) * 4; if (n > 100000 || r.n() < o + size_t(n) * each || shots.size() + n > 2000000) return false;
                for (UINT i = 0; i < n; i++) { UINT dd = d, sz = s, gg = i ? g : first; int sh = 0; if (f & 256) { dd = B4(r.p + o); o += 4; } if (f & 512) { sz = B4(r.p + o); o += 4; } if (f & 1024) { gg = B4(r.p + o); o += 4; } if (f & 2048) { sh = int(B4(r.p + o)); o += 4; } shots.push_back({pos, sz, t, sh, !(gg >> 16 & 1)}); pos += sz; t += dd; } }
            had = t; }
        return true;
    }
    bool Parse(const std::wstring& path) {
        file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr); LARGE_INTEGER all; if (file == INVALID_HANDLE_VALUE || !GetFileSizeEx(file, &all)) return false; LONGLONG at = 0; UINT track = 0, def[3]{}; std::vector<BYTE> b; bool moov = false;
        for (int k = 0; k < 20000 && at + 8 <= all.QuadPart; k++) {
            BYTE hd[16]{}; if (!Read(at, hd, at + 16 <= all.QuadPart ? 16 : 8)) return false; ULONGLONG s = B4(hd); UINT tag = B4(hd + 4), n = 8; if (s == 1) { s = B8(hd + 8); n = 16; } if (!s) s = ULONGLONG(all.QuadPart - at); if (s < n || s > ULONGLONG(all.QuadPart - at)) break; bool mv = tag == B4((const BYTE*)"moov"), mf = tag == B4((const BYTE*)"moof");
            if ((mv || mf) && s < 64u << 20) { b.resize(size_t(s) - n); if (!Read(at + n, b.data(), UINT(b.size()))) return false; Box in{b.data(), b.data() + b.size()};
                if (mv && moov) return false; if (mv) { Box walk = in, tr; UINT t; bool ok = false; for (int tries = 0; !ok && tries < 32 && Step(walk, tr, t); tries++) if (t == B4((const BYTE*)"trak")) ok = Track(tr, track); if (!ok) return false; moov = true; if (Box ex = Find(in, "mvex")) { Box w2 = ex, tx; while (Step(w2, tx, t)) if (t == B4((const BYTE*)"trex") && tx.n() >= 24 && B4(tx.p + 4) == track) { def[0] = B4(tx.p + 12); def[1] = B4(tx.p + 16); def[2] = B4(tx.p + 20); } } }
                else if (!moov || !Piece(in, at, track, def)) return false; }
            at += LONGLONG(s);
        }
        if (shots.size() < 2 || !shots[0].key || !had) return false; for (auto& s : shots) if (s.at < 0 || !s.size || s.size > 40u << 20 || s.at > all.QuadPart - LONGLONG(s.size)) return false; length = double(had) / scale; fps = shots.size() / length; return fps > 1 && fps < 480;
    }
    bool Track(Box tr, UINT& id) {
        Box md = Find(tr, "mdia"), hd = Find(tr, "tkhd"); if (!md || !hd) return false; Box hr = Find(md, "hdlr"), mh = Find(md, "mdhd"), mi = Find(md, "minf"); if (!hr || hr.n() < 12 || B4(hr.p + 8) != B4((const BYTE*)"vide") || !mh || !mi) return false; Box st = Find(mi, "stbl"); Box sd = st ? Find(st, "stsd") : Box{}; if (!sd || sd.n() < 16) return false;
        bool v1 = hd.n() && hd.p[0] == 1; if (hd.n() < (v1 ? 96u : 84u) || mh.n() < 16 || mh.n() < (mh.p[0] == 1 ? 24u : 16u)) return false; id = B4(hd.p + (v1 ? 20 : 12)); scale = B4(mh.p + (mh.p[0] == 1 ? 20 : 12)); const BYTE* m = hd.p + (v1 ? 52 : 40); int a = int(B4(m)), c = int(B4(m + 4)); turn = a > 0 ? 0 : a < 0 ? 180 : c > 0 ? 90 : 270; if (!scale) return false;
        Box en{sd.p + 8, sd.e}, e; UINT tag; if (!Step(en, e, tag) || e.n() < 78) return false; hevc = tag == B4((const BYTE*)"hvc1") || tag == B4((const BYTE*)"hev1"); if (!hevc && tag != B4((const BYTE*)"avc1") && tag != B4((const BYTE*)"avc3")) return false; w = e.p[24] << 8 | e.p[25]; h = e.p[26] << 8 | e.p[27];
        Box in{e.p + 78, e.e}, cf = Find(in, hevc ? "hvcC" : "avcC"); return cf && Setup(cf) && w && h && Tables(st);
    }

    static bool No(const wchar_t* w) { if (Tracing()) Log(L"vídeo por el lector de Windows: %s", w); return false; }
    LONGLONG Pts(size_t i) const { return LONGLONG(shots[i].time) + shots[i].shift; }
    bool Open(const std::wstring& path, ID3D11Device* dev, ID3D11DeviceContext* ctx) {
        if (!Parse(path) || hevc) return No(L"formato"); if (turn) return No(L"girado"); int id = -1;
        for (size_t i = 0; i + 4 < head.size();) { size_t e = i + 4; while (e + 4 <= head.size() && B4(&head[e]) != 1) e++; if (e + 4 > head.size()) e = head.size(); if (!Param(&head[i + 4], UINT(e - i - 4), id)) return No(avc.why); i = e; }
        // Cuántas imágenes hay que tener esperando porque llegan antes de tiempo
        order.resize(shots.size()); for (size_t i = 0; i < shots.size(); i++) order[i] = Pts(i); std::sort(order.begin(), order.end()); passed.assign(order.size(), 0); int most = 0; for (size_t i = 0; i < shots.size(); i++) { if (i && order[i] == order[i - 1]) return No(L"tiempos repetidos"); most = std::max(most, int(i) - int(std::lower_bound(order.begin(), order.end(), Pts(i)) - order.begin())); if (int(std::lower_bound(order.begin(), order.end(), Pts(i)) - order.begin()) - int(i) > 16) return No(L"orden"); }
        most = 0; { size_t out = 0; std::vector<LONGLONG> in; for (size_t i = 0; i < shots.size(); i++) { in.push_back(Pts(i)); for (;;) { auto k = std::find(in.begin(), in.end(), order[out]); if (k == in.end()) break; in.erase(k); if (++out == order.size()) break; } most = std::max(most, (int)in.size()); if (most > 16 || out == order.size()) break; } } if (most > 16) return No(L"orden");
        if (id < 0 || !avc.Start(dev, ctx, id, most)) return No(avc.why); auto& s = avc.sps[id]; w = UINT(s.w - s.cl - s.cr); h = UINT(s.h - s.ct - s.cb); int i; if (!Next(i)) return No(avc.why); due = next = 0; for (auto& f : avc.pool) f = {}; avc.shown = -1; return true;
    }
    bool Param(const BYTE* p, UINT n, int& id) { int t = n ? p[0] & 31 : 0; if (t == 7) { if (!avc.ReadSps(p + 1, n - 1)) return false; if (id < 0) for (int k = 0; k < 32; k++) if (avc.sps[k].ok) id = k; } else if (t == 8) return avc.ReadPps(p + 1, n - 1); return true; }
    bool Feed() {      // la siguiente imagen comprimida; tras la última, otra vez la primera
        if (next >= shots.size()) next = 0; size_t me = next++; auto& s = shots[me];
        // Se lee del disco de medio mega en medio mega: muchas menos idas y venidas que imagen a imagen.
        if (s.at < from || s.at + s.size > from + LONGLONG(buf.size())) { LARGE_INTEGER all; GetFileSizeEx(file, &all); if (all.QuadPart - s.at < LONGLONG(s.size)) { buf.clear(); return avc.No(L"disco"); } UINT n = UINT(std::min<LONGLONG>(std::max<LONGLONG>(s.size, 512 << 10), all.QuadPart - s.at)); buf.resize(n); from = s.at; if (!Read(from, buf.data(), n)) { buf.clear(); return avc.No(L"disco"); } }
        const BYTE *q = buf.data() + (s.at - from), *e = q + s.size; std::vector<std::pair<const BYTE*, UINT>> cut; int none = 0;
        while (UINT(e - q) > prefix) { UINT n = 0; for (UINT i = 0; i < prefix; i++) n = n << 8 | *q++; if (n > UINT(e - q)) return avc.No(L"archivo"); int t = n ? q[0] & 31 : 0; if (t == 1 || t == 5) cut.push_back({q, n}); else if (t >= 2 && t <= 4) return avc.No(L"trozos separados"); else if ((t == 7 || t == 8) && !Param(q, n, none)) return false; q += n; }
        // Una imagen que no se va a enseñar y que ninguna otra necesita ni se descodifica.
        if (step > 1 && !cut.empty() && !(cut[0].first[0] >> 5 & 3)) { size_t r = std::lower_bound(order.begin(), order.end(), Pts(me)) - order.begin(), ahead = r >= due ? r - due : r + order.size() - due; if ((ahead + step * 8 - aim) % step) { passed[r] = 1; return true; } }
        return avc.Decode(cut, Pts(me));
    }
    bool Next(int& slot) {      // la siguiente en el orden en que se ve
        if (due >= order.size()) due = 0; for (int k = 0; k < 40; k++) { if (passed[due]) { passed[due++] = 0; aim = (aim + step - 1) % step; slot = std::max(0, avc.shown); return true; } for (int i = 0; i < (int)avc.pool.size(); i++) if (avc.pool[i].wait && avc.pool[i].pts == order[due]) { avc.pool[i].wait = false; avc.shown = slot = i; due++; aim = (aim + step - 1) % step; return true; } if (!Feed()) return false; } return avc.No(L"falta una imagen");
    }
    LONGLONG At() const { return due ? (order[due - 1] - order[0]) * 10000000 / scale : 0; }
};

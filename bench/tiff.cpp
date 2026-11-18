#include "tiff.h"

#include <algorithm>
#include <fstream>
#include <iterator>

namespace {
struct Reader {
    const std::vector<uint8_t>& b;
    bool le;
    uint32_t u16(size_t o) const {
        if (o + 2 > b.size()) return 0;
        return le ? (b[o] | b[o + 1] << 8) : (b[o] << 8 | b[o + 1]);
    }
    uint32_t u32(size_t o) const {
        if (o + 4 > b.size()) return 0;
        return le ? (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | uint32_t(b[o + 3]) << 24)
                  : (uint32_t(b[o]) << 24 | b[o + 1] << 16 | b[o + 2] << 8 | b[o + 3]);
    }
};
bool fail(std::string* err, const char* m) {
    if (err) *err = m;
    return false;
}
}  // namespace

bool readTiff(const std::string& path, GrayImage& out, std::string* err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return fail(err, "cannot open file");
    std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (b.size() < 8) return fail(err, "file too small");
    Reader r{b, b[0] == 'I'};
    if (!((b[0] == 'I' && b[1] == 'I') || (b[0] == 'M' && b[1] == 'M')) || r.u16(2) != 42)
        return fail(err, "not a TIFF");

    size_t ifd = r.u32(4);
    uint32_t n = r.u16(ifd);
    uint32_t w = 0, h = 0, bps = 8, comp = 1, photo = 1, spp = 1, rows = 0;
    std::vector<uint32_t> offs, counts;
    auto values = [&](size_t e, std::vector<uint32_t>& v) {
        uint32_t type = r.u16(e + 2), cnt = r.u32(e + 4);
        size_t sz = type == 3 ? 2 : 4;
        size_t base = cnt * sz <= 4 ? e + 8 : r.u32(e + 8);
        for (uint32_t i = 0; i < cnt; ++i) v.push_back(sz == 2 ? r.u16(base + i * 2) : r.u32(base + i * 4));
    };
    for (uint32_t i = 0; i < n; ++i) {
        size_t e = ifd + 2 + i * 12;
        uint32_t tag = r.u16(e);
        std::vector<uint32_t> v;
        values(e, v);
        uint32_t v0 = v.empty() ? 0 : v[0];
        switch (tag) {
            case 256: w = v0; break;
            case 257: h = v0; break;
            case 258: bps = v0; break;
            case 259: comp = v0; break;
            case 262: photo = v0; break;
            case 273: offs = v; break;
            case 277: spp = v0; break;
            case 278: rows = v0; break;
            case 279: counts = v; break;
        }
    }
    if (!w || !h || bps != 8 || comp != 1 || spp != 1 || offs.empty())
        return fail(err, "unsupported TIFF (need uncompressed 8-bit gray)");
    if (!rows) rows = h;
    out.width = static_cast<int>(w);
    out.height = static_cast<int>(h);
    out.pixels.assign(size_t(w) * h, 0);
    size_t pos = 0;
    for (size_t s = 0; s < offs.size() && pos < out.pixels.size(); ++s) {
        size_t len = std::min<size_t>(size_t(rows) * w, out.pixels.size() - pos);
        if (offs[s] + len > b.size()) return fail(err, "truncated strip");
        std::copy_n(b.begin() + offs[s], len, out.pixels.begin() + pos);
        pos += len;
    }
    if (photo == 0)
        for (auto& p : out.pixels) p = static_cast<uint8_t>(255 - p);
    return true;
}

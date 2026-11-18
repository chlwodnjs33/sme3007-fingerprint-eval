#include "eval/image.h"

#include <algorithm>
#include <cstring>

namespace fpe {

const std::vector<SensorProfile>& sensorProfiles() {
    static const std::vector<SensorProfile> p = {
        {1, 448, 478, "FVC2000_DB3", "FVC2000 DB3 (capacitive, 500 dpi)"},
        {2, 300, 300, "FVC2002_DB3", "FVC2002 DB3 (capacitive, 500 dpi)"},
        {3, 640, 480, "FVC2004_DB1", "FVC2004 DB1 (optical, 500 dpi)"},
        {5, 280, 320, "DIG00", "K-NBTC IZZIX FD-100"},
        {7, 292, 525, "PER00", "K-NBTC UareU (Digital Persona)"},
        {8, 248, 292, "NIT00", "K-NBTC EyeD Hamster (NITGEN)"},
        {9, 288, 320, "HUN00", "K-NBTC Magic Secure2500"},
    };
    return p;
}

const SensorProfile* findSensor(int iType) {
    for (const auto& s : sensorProfiles())
        if (s.iType == iType) return &s;
    return nullptr;
}

bool isImageExtension(const std::string& e) {
    return e == ".tif" || e == ".tiff" || e == ".bmp" || e == ".pgm" || e == ".raw";
}

namespace {
bool fail(std::string* err, const std::string& m) {
    if (err) *err = m;
    return false;
}

struct Bytes {
    const std::vector<uint8_t>& b;
    bool le = true;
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

bool loadTiff(const std::vector<uint8_t>& b, GrayImage& out, std::string* err) {
    if (b.size() < 8) return fail(err, "file too small");
    Bytes r{b, b[0] == 'I'};
    if (!((b[0] == 'I' && b[1] == 'I') || (b[0] == 'M' && b[1] == 'M')) || r.u16(2) != 42) return fail(err, "not a TIFF file");
    size_t ifd = r.u32(4);
    uint32_t n = r.u16(ifd);
    uint32_t w = 0, h = 0, bps = 8, comp = 1, photo = 1, spp = 1, rows = 0;
    std::vector<uint32_t> offs;
    for (uint32_t i = 0; i < n; ++i) {
        size_t e = ifd + 2 + i * 12;
        uint32_t tag = r.u16(e), type = r.u16(e + 2), cnt = r.u32(e + 4);
        size_t sz = type == 3 ? 2 : 4;
        size_t base = cnt * sz <= 4 ? e + 8 : r.u32(e + 8);
        std::vector<uint32_t> v;
        for (uint32_t k = 0; k < cnt && k < 65536; ++k) v.push_back(sz == 2 ? r.u16(base + k * 2) : r.u32(base + k * 4));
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
        }
    }
    if (!w || !h || w > 20000 || h > 20000) return fail(err, "invalid TIFF dimensions");
    if (bps != 8 || comp != 1 || spp != 1 || offs.empty())
        return fail(err, "unsupported TIFF (only uncompressed 8-bit grayscale)");
    if (!rows) rows = h;
    out.width = static_cast<int>(w);
    out.height = static_cast<int>(h);
    out.pixels.assign(size_t(w) * h, 0);
    size_t pos = 0;
    for (size_t s = 0; s < offs.size() && pos < out.pixels.size(); ++s) {
        size_t len = std::min<size_t>(size_t(rows) * w, out.pixels.size() - pos);
        if (offs[s] + len > b.size()) return fail(err, "truncated TIFF strip");
        std::copy_n(b.begin() + offs[s], len, out.pixels.begin() + pos);
        pos += len;
    }
    if (photo == 0)
        for (auto& p : out.pixels) p = static_cast<uint8_t>(255 - p);
    return true;
}

bool loadBmp(const std::vector<uint8_t>& b, GrayImage& out, std::string* err) {
    Bytes r{b, true};
    if (b.size() < 54 || b[0] != 'B' || b[1] != 'M') return fail(err, "not a BMP file");
    uint32_t dataOff = r.u32(10), hdr = r.u32(14);
    int32_t w = static_cast<int32_t>(r.u32(18)), hraw = static_cast<int32_t>(r.u32(22));
    uint32_t bpp = r.u16(28), comp = r.u32(30);
    if (w <= 0 || hraw == 0 || w > 20000 || std::abs(hraw) > 20000) return fail(err, "invalid BMP dimensions");
    if (comp != 0 && comp != 3) return fail(err, "compressed BMP not supported");
    if (bpp != 8 && bpp != 24 && bpp != 32) return fail(err, "unsupported BMP bit depth");
    const bool bottomUp = hraw > 0;
    const int h = std::abs(hraw);
    const size_t stride = ((size_t(w) * bpp + 31) / 32) * 4;
    if (dataOff + stride * h > b.size()) return fail(err, "truncated BMP");
    uint8_t lut[256];
    for (int i = 0; i < 256; ++i) lut[i] = static_cast<uint8_t>(i);
    if (bpp == 8) {
        size_t pal = 14 + hdr;
        uint32_t nColors = r.u32(46);
        if (nColors == 0) nColors = 256;
        for (uint32_t i = 0; i < nColors && i < 256 && pal + 4 * i + 3 <= b.size(); ++i) {
            const uint8_t* c = &b[pal + 4 * i];  // B G R 0
            lut[i] = static_cast<uint8_t>((c[2] * 299 + c[1] * 587 + c[0] * 114 + 500) / 1000);
        }
    }
    out.width = w;
    out.height = h;
    out.pixels.assign(size_t(w) * h, 0);
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = &b[dataOff + stride * (bottomUp ? h - 1 - y : y)];
        uint8_t* dst = &out.pixels[size_t(y) * w];
        for (int x = 0; x < w; ++x) {
            if (bpp == 8) dst[x] = lut[row[x]];
            else {
                const uint8_t* p = row + x * (bpp / 8);
                dst[x] = static_cast<uint8_t>((p[2] * 299 + p[1] * 587 + p[0] * 114 + 500) / 1000);
            }
        }
    }
    return true;
}

bool loadPgm(const std::vector<uint8_t>& b, GrayImage& out, std::string* err) {
    if (b.size() < 8 || b[0] != 'P' || b[1] != '5') return fail(err, "not a binary PGM (P5)");
    size_t i = 2;
    auto next = [&](long& v) {
        for (;;) {
            while (i < b.size() && std::isspace(b[i])) ++i;
            if (i < b.size() && b[i] == '#') { while (i < b.size() && b[i] != '\n') ++i; continue; }
            break;
        }
        v = 0;
        bool any = false;
        while (i < b.size() && std::isdigit(b[i])) v = v * 10 + (b[i++] - '0'), any = true;
        return any;
    };
    long w = 0, h = 0, mx = 0;
    if (!next(w) || !next(h) || !next(mx) || w <= 0 || h <= 0 || mx <= 0 || mx > 255) return fail(err, "unsupported PGM header");
    ++i;  // single whitespace after maxval
    if (i + size_t(w) * h > b.size()) return fail(err, "truncated PGM");
    out.width = static_cast<int>(w);
    out.height = static_cast<int>(h);
    out.pixels.assign(b.begin() + i, b.begin() + i + size_t(w) * h);
    return true;
}
}  // namespace

bool loadImage(const fs::path& path, GrayImage& out, std::string* error, int rawWidth, int rawHeight) {
    out = GrayImage{};
    std::vector<uint8_t> b;
    if (!readFileBytes(path, b)) return fail(error, "cannot read file");
    const std::string ext = toLower(toUtf8(path.extension()));
    if (ext == ".tif" || ext == ".tiff") return loadTiff(b, out, error);
    if (ext == ".bmp") return loadBmp(b, out, error);
    if (ext == ".pgm") return loadPgm(b, out, error);
    if (ext == ".raw") {
        if (rawWidth <= 0 || rawHeight <= 0) return fail(error, "RAW image needs a sensor size (select iType)");
        if (b.size() != size_t(rawWidth) * rawHeight)
            return fail(error, "RAW size " + std::to_string(b.size()) + " bytes does not match " +
                                   std::to_string(rawWidth) + "x" + std::to_string(rawHeight));
        out.width = rawWidth;
        out.height = rawHeight;
        out.pixels = std::move(b);
        return true;
    }
    return fail(error, "unsupported image format: " + ext);
}

}  // namespace fpe

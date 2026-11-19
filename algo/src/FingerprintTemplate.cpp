// Self-describing template format (KISA_Compare receives no length, so the
// header carries everything needed to parse it safely).
//   "FPT1" | u16 version | u16 width | u16 height | u16 count | count x Rec
//   Rec = u16 x | u16 y | u16 theta(0..65535 = 0..2pi) | u8 type | u8 quality
// Version 2 appends the block orientation field:
//   u8 block | u16 bw | u16 bh | bw*bh x (u8 dir 0..179 deg, 255 = background | u8 quality 0..255)
// Version 3 appends the downsampled enhanced ridge image:
//   u8 scale | u16 rw | u16 rh | rw*rh x u8 (0 = background, else 128 + response)
#include <algorithm>
#include <cmath>
#include <cstring>

#include "fp/fpalgo.h"

namespace fp {
namespace {
constexpr uint16_t kVersion = 3;
constexpr size_t kHeader = 12, kRec = 8;
constexpr float kTwoPi = 6.28318530718f;

void put16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(static_cast<uint8_t>(v & 0xff));
    b.push_back(static_cast<uint8_t>(v >> 8));
}
uint16_t get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
}  // namespace

std::vector<uint8_t> serialize(const Template& t) {
    std::vector<uint8_t> b{'F', 'P', 'T', '1'};
    put16(b, kVersion);
    put16(b, static_cast<uint16_t>(t.width));
    put16(b, static_cast<uint16_t>(t.height));
    put16(b, static_cast<uint16_t>(t.minutiae.size()));
    for (const auto& m : t.minutiae) {
        put16(b, static_cast<uint16_t>(std::lround(std::max(0.f, m.x))));
        put16(b, static_cast<uint16_t>(std::lround(std::max(0.f, m.y))));
        put16(b, static_cast<uint16_t>(std::lround(m.theta / kTwoPi * 65536.f) & 0xffff));
        b.push_back(m.type);
        b.push_back(m.quality);
    }
    b.push_back(static_cast<uint8_t>(t.ofBlock));
    put16(b, static_cast<uint16_t>(t.ofW));
    put16(b, static_cast<uint16_t>(t.ofH));
    for (size_t i = 0; i < t.ofDir.size(); ++i) {
        b.push_back(t.ofDir[i]);
        b.push_back(t.ofQual[i]);
    }
    b.push_back(static_cast<uint8_t>(t.rdScale));
    put16(b, static_cast<uint16_t>(t.rdW));
    put16(b, static_cast<uint16_t>(t.rdH));
    b.insert(b.end(), t.ridge.begin(), t.ridge.end());
    return b;
}

bool deserialize(const uint8_t* d, size_t maxLen, Template& out) {
    out = Template{};
    if (!d || maxLen < kHeader || std::memcmp(d, "FPT1", 4) != 0 || get16(d + 4) < 1 ||
        get16(d + 4) > kVersion)
        return false;
    const uint16_t ver = get16(d + 4);
    out.width = get16(d + 6);
    out.height = get16(d + 8);
    size_t n = get16(d + 10);
    if (kHeader + n * kRec > maxLen) return false;
    out.minutiae.resize(n);
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* r = d + kHeader + i * kRec;
        Minutia& m = out.minutiae[i];
        m.x = get16(r);
        m.y = get16(r + 2);
        m.theta = get16(r + 4) / 65536.f * kTwoPi;
        m.type = r[6];
        m.quality = r[7];
    }
    if (ver >= 2) {
        size_t off = kHeader + n * kRec;
        if (off + 5 > maxLen) return false;
        out.ofBlock = d[off];
        out.ofW = get16(d + off + 1);
        out.ofH = get16(d + off + 3);
        size_t cells = static_cast<size_t>(out.ofW) * out.ofH;
        off += 5;
        if (off + 2 * cells > maxLen) return false;
        out.ofDir.resize(cells);
        out.ofQual.resize(cells);
        for (size_t i = 0; i < cells; ++i) out.ofDir[i] = d[off + 2 * i], out.ofQual[i] = d[off + 2 * i + 1];
        off += 2 * cells;
        if (ver >= 3) {
            if (off + 5 > maxLen) return false;
            out.rdScale = d[off];
            out.rdW = get16(d + off + 1);
            out.rdH = get16(d + off + 3);
            off += 5;
            size_t px = static_cast<size_t>(out.rdW) * out.rdH;
            if (off + px > maxLen) return false;
            out.ridge.assign(d + off, d + off + px);
        }
    }
    return true;
}

}  // namespace fp

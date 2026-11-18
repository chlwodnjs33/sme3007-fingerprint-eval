// Self-describing template format (KISA_Compare receives no length, so the
// header carries everything needed to parse it safely).
//   "FPT1" | u16 version | u16 width | u16 height | u16 count | count x Rec
//   Rec = u16 x | u16 y | u16 theta(0..65535 = 0..2pi) | u8 type | u8 quality
#include <algorithm>
#include <cmath>
#include <cstring>

#include "fp/fpalgo.h"

namespace fp {
namespace {
constexpr uint16_t kVersion = 1;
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
    return b;
}

bool deserialize(const uint8_t* d, size_t maxLen, Template& out) {
    out = Template{};
    if (!d || maxLen < kHeader || std::memcmp(d, "FPT1", 4) != 0 || get16(d + 4) != kVersion) return false;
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
    return true;
}

}  // namespace fp

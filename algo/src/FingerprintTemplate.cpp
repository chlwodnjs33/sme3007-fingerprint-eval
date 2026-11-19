#include "fp/FingerprintTemplate.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace fp {

namespace {
constexpr uint16_t kVersion = 3;
constexpr size_t kHeaderBytes = 12, kMinutiaBytes = 8;
constexpr float kTwoPi = 6.28318530718f;

void put16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(static_cast<uint8_t>(v & 0xff));
    b.push_back(static_cast<uint8_t>(v >> 8));
}
uint16_t get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
}  // namespace

std::vector<uint8_t> FingerprintTemplate::toBytes() const {
    std::vector<uint8_t> b{'F', 'P', 'T', '1'};
    put16(b, kVersion);
    put16(b, static_cast<uint16_t>(width));
    put16(b, static_cast<uint16_t>(height));
    put16(b, static_cast<uint16_t>(minutiae.size()));
    for (const Minutia& m : minutiae) {
        put16(b, static_cast<uint16_t>(std::lround(std::max(0.f, m.x))));
        put16(b, static_cast<uint16_t>(std::lround(std::max(0.f, m.y))));
        put16(b, static_cast<uint16_t>(std::lround(m.theta / kTwoPi * 65536.f) & 0xffff));
        b.push_back(m.type);
        b.push_back(m.quality);
    }
    b.push_back(static_cast<uint8_t>(ofBlock));
    put16(b, static_cast<uint16_t>(ofW));
    put16(b, static_cast<uint16_t>(ofH));
    for (size_t i = 0; i < ofDir.size(); ++i) {
        b.push_back(ofDir[i]);
        b.push_back(ofQual[i]);
    }
    b.push_back(static_cast<uint8_t>(rdScale));
    put16(b, static_cast<uint16_t>(rdW));
    put16(b, static_cast<uint16_t>(rdH));
    b.insert(b.end(), ridge.begin(), ridge.end());
    return b;
}

FingerprintTemplate FingerprintTemplate::fromBytes(const uint8_t* d, size_t maxLength) {
    if (!d || maxLength < kHeaderBytes || std::memcmp(d, "FPT1", 4) != 0) throw TemplateFormatError("not a template");
    const uint16_t version = get16(d + 4);
    if (version < 1 || version > kVersion) throw TemplateFormatError("unsupported template version");

    FingerprintTemplate t;
    t.width = get16(d + 6);
    t.height = get16(d + 8);
    const size_t count = get16(d + 10);
    if (kHeaderBytes + count * kMinutiaBytes > maxLength) throw TemplateFormatError("truncated minutiae");
    t.minutiae.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* r = d + kHeaderBytes + i * kMinutiaBytes;
        Minutia& m = t.minutiae[i];
        m.x = get16(r);
        m.y = get16(r + 2);
        m.theta = get16(r + 4) / 65536.f * kTwoPi;
        m.type = r[6];
        m.quality = r[7];
    }
    if (version < 2) return t;

    // 버전 2: 블록 방향장
    size_t pos = kHeaderBytes + count * kMinutiaBytes;
    if (pos + 5 > maxLength) throw TemplateFormatError("truncated orientation field");
    t.ofBlock = d[pos];
    t.ofW = get16(d + pos + 1);
    t.ofH = get16(d + pos + 3);
    const size_t cells = static_cast<size_t>(t.ofW) * t.ofH;
    pos += 5;
    if (pos + 2 * cells > maxLength) throw TemplateFormatError("truncated orientation field");
    t.ofDir.resize(cells);
    t.ofQual.resize(cells);
    for (size_t i = 0; i < cells; ++i) t.ofDir[i] = d[pos + 2 * i], t.ofQual[i] = d[pos + 2 * i + 1];
    pos += 2 * cells;
    if (version < 3) return t;

    // 버전 3: 축소 융선 영상
    if (pos + 5 > maxLength) throw TemplateFormatError("truncated ridge image");
    t.rdScale = d[pos];
    t.rdW = get16(d + pos + 1);
    t.rdH = get16(d + pos + 3);
    pos += 5;
    const size_t pixels = static_cast<size_t>(t.rdW) * t.rdH;
    if (pos + pixels > maxLength) throw TemplateFormatError("truncated ridge image");
    t.ridge.assign(d + pos, d + pos + pixels);
    return t;
}

}  // namespace fp

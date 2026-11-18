#include "eval/zip.h"

#include <array>
#include <cstring>

namespace fpe {

uint32_t crc32(const void* data, size_t n) {
    static const std::array<uint32_t, 256> table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = 0xFFFFFFFFu;
    const auto* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < n; ++i) c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

namespace {
void put16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(static_cast<uint8_t>(v));
    b.push_back(static_cast<uint8_t>(v >> 8));
}
void put32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
constexpr uint16_t kDosTime = 0, kDosDate = (46 << 9) | (1 << 5) | 1;  // 2026-01-01 (fixed: reproducible archives)
}  // namespace

void ZipWriter::add(const std::string& name, const void* data, size_t n) {
    Entry e{name, crc32(data, n), static_cast<uint32_t>(n), static_cast<uint32_t>(out_.size())};
    put32(out_, 0x04034b50);
    put16(out_, 20);       // version needed
    put16(out_, 1 << 11);  // UTF-8 names
    put16(out_, 0);        // stored
    put16(out_, kDosTime);
    put16(out_, kDosDate);
    put32(out_, e.crc);
    put32(out_, e.size);
    put32(out_, e.size);
    put16(out_, static_cast<uint16_t>(name.size()));
    put16(out_, 0);
    out_.insert(out_.end(), name.begin(), name.end());
    const auto* p = static_cast<const uint8_t*>(data);
    out_.insert(out_.end(), p, p + n);
    entries_.push_back(e);
}

std::vector<uint8_t> ZipWriter::finish() {
    const uint32_t cdStart = static_cast<uint32_t>(out_.size());
    for (const auto& e : entries_) {
        put32(out_, 0x02014b50);
        put16(out_, 20);
        put16(out_, 20);
        put16(out_, 1 << 11);
        put16(out_, 0);
        put16(out_, kDosTime);
        put16(out_, kDosDate);
        put32(out_, e.crc);
        put32(out_, e.size);
        put32(out_, e.size);
        put16(out_, static_cast<uint16_t>(e.name.size()));
        put16(out_, 0);
        put16(out_, 0);
        put16(out_, 0);
        put16(out_, 0);
        put32(out_, 0);
        put32(out_, e.offset);
        out_.insert(out_.end(), e.name.begin(), e.name.end());
    }
    const uint32_t cdSize = static_cast<uint32_t>(out_.size()) - cdStart;
    put32(out_, 0x06054b50);
    put16(out_, 0);
    put16(out_, 0);
    put16(out_, static_cast<uint16_t>(entries_.size()));
    put16(out_, static_cast<uint16_t>(entries_.size()));
    put32(out_, cdSize);
    put32(out_, cdStart);
    put16(out_, 0);
    return std::move(out_);
}

}  // namespace fpe

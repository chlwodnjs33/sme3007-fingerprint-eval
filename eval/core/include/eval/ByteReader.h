// 바이트 배열에서 16/32비트 정수를 읽는다 (리틀/빅 엔디언). 범위를 벗어나면 0.
// TiffReader와 BmpReader가 함께 쓴다.
#pragma once
#include <cstdint>
#include <vector>

namespace fpe {

class ByteReader {
public:
    ByteReader(const std::vector<uint8_t>& bytes, bool littleEndian) : m_bytes(bytes), m_little(littleEndian) {}

    uint32_t u16(size_t o) const {
        if (o + 2 > m_bytes.size()) return 0;
        const auto& b = m_bytes;
        return m_little ? (b[o] | b[o + 1] << 8) : (b[o] << 8 | b[o + 1]);
    }
    uint32_t u32(size_t o) const {
        if (o + 4 > m_bytes.size()) return 0;
        const auto& b = m_bytes;
        return m_little ? (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | uint32_t(b[o + 3]) << 24)
                        : (uint32_t(b[o]) << 24 | b[o + 1] << 16 | b[o + 2] << 8 | b[o + 3]);
    }

private:
    const std::vector<uint8_t>& m_bytes;
    bool m_little;
};

}  // namespace fpe

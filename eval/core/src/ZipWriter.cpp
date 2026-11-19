#include "eval/ZipWriter.h"

#include <array>

namespace fpe {

uint32_t crc32(const void* data, size_t size) {
    static const std::array<uint32_t, 256> table = [] {  // 처음 한 번만 계산하는 표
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
    for (size_t i = 0; i < size; ++i) c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

namespace {
constexpr uint16_t kDosTime = 0, kDosDate = (46 << 9) | (1 << 5) | 1;  // 2026-01-01 고정: 같은 내용이면 같은 파일
}

void ZipWriter::put16(uint16_t v) {
    m_bytes.push_back(static_cast<uint8_t>(v));
    m_bytes.push_back(static_cast<uint8_t>(v >> 8));
}

void ZipWriter::put32(uint32_t v) {
    for (int i = 0; i < 4; ++i) m_bytes.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

void ZipWriter::add(const std::string& name, const void* data, size_t size) {
    const Entry e{name, crc32(data, size), static_cast<uint32_t>(size), static_cast<uint32_t>(m_bytes.size())};
    // 로컬 파일 머리말
    put32(0x04034b50);
    put16(20);       // 필요한 버전
    put16(1 << 11);  // 파일 이름이 UTF-8
    put16(0);        // 압축 안 함
    put16(kDosTime);
    put16(kDosDate);
    put32(e.crc);
    put32(e.size);
    put32(e.size);
    put16(static_cast<uint16_t>(name.size()));
    put16(0);
    m_bytes.insert(m_bytes.end(), name.begin(), name.end());
    const auto* p = static_cast<const uint8_t*>(data);
    m_bytes.insert(m_bytes.end(), p, p + size);
    m_entries.push_back(e);
}

std::vector<uint8_t> ZipWriter::finish() {
    // 중앙 디렉터리: 파일마다 위치 정보
    const uint32_t directoryStart = static_cast<uint32_t>(m_bytes.size());
    for (const Entry& e : m_entries) {
        put32(0x02014b50);
        put16(20);
        put16(20);
        put16(1 << 11);
        put16(0);
        put16(kDosTime);
        put16(kDosDate);
        put32(e.crc);
        put32(e.size);
        put32(e.size);
        put16(static_cast<uint16_t>(e.name.size()));
        put16(0);
        put16(0);
        put16(0);
        put16(0);
        put32(0);
        put32(e.offset);
        m_bytes.insert(m_bytes.end(), e.name.begin(), e.name.end());
    }
    const uint32_t directorySize = static_cast<uint32_t>(m_bytes.size()) - directoryStart;
    // 끝 표시
    put32(0x06054b50);
    put16(0);
    put16(0);
    put16(static_cast<uint16_t>(m_entries.size()));
    put16(static_cast<uint16_t>(m_entries.size()));
    put32(directorySize);
    put32(directoryStart);
    put16(0);
    return std::move(m_bytes);
}

}  // namespace fpe

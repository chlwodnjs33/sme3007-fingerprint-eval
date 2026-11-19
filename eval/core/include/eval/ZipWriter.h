// 아주 작은 ZIP 파일 작성기 (압축하지 않고 저장 + CRC-32). Word 문서(.docx) 묶음을 만들 때 쓴다.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fpe {

uint32_t crc32(const void* data, size_t size);

class ZipWriter {
public:
    // [함수 오버로딩] 같은 이름으로 문자열/바이트 배열을 모두 받는다
    void add(const std::string& name, const std::string& data) { add(name, data.data(), data.size()); }
    void add(const std::string& name, const void* data, size_t size);
    std::vector<uint8_t> finish();  // 완성된 ZIP 파일 내용

private:
    struct Entry {
        std::string name;
        uint32_t crc, size, offset;
    };
    void put16(uint16_t v);
    void put32(uint32_t v);

    std::vector<uint8_t> m_bytes;
    std::vector<Entry> m_entries;
};

}  // namespace fpe

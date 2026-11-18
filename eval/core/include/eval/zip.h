// Minimal ZIP archive writer (stored entries + CRC-32), enough for Office Open XML (.docx) packages.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fpe {

uint32_t crc32(const void* data, size_t n);

class ZipWriter {
public:
    void add(const std::string& name, const std::string& data) { add(name, data.data(), data.size()); }
    void add(const std::string& name, const void* data, size_t n);
    std::vector<uint8_t> finish();  // complete archive bytes

private:
    struct Entry {
        std::string name;
        uint32_t crc, size, offset;
    };
    std::vector<uint8_t> out_;
    std::vector<Entry> entries_;
};

}  // namespace fpe

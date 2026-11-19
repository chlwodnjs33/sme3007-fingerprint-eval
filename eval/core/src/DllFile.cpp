#include "eval/DllFile.h"

#include <algorithm>
#include <cstring>

#include "eval/Errors.h"

namespace fpe {

namespace {
// [함수 템플릿] 바이트 배열의 off 위치에서 T 형 값을 읽는다. 범위를 벗어나면 false.
template <typename T>
bool readAt(const std::vector<uint8_t>& bytes, size_t offset, T& value) {
    if (offset + sizeof(T) > bytes.size()) return false;
    std::memcpy(&value, bytes.data() + offset, sizeof(T));
    return true;
}
}  // namespace

DllFile::DllFile(const fs::path& path) : m_path(path) {
    std::vector<uint8_t> bytes;
    try {
        bytes = readFile(path);
    } catch (const FileError&) {
        throw AlgorithmError("cannot read file");
    }
    uint16_t mz = 0, machine = 0;
    uint32_t peOffset = 0, signature = 0;
    if (!readAt(bytes, 0, mz) || mz != 0x5A4D) throw AlgorithmError("not a PE file (missing MZ header)");
    if (!readAt(bytes, 0x3C, peOffset) || !readAt(bytes, peOffset, signature) || signature != 0x00004550)
        throw AlgorithmError("not a PE file (missing PE signature)");
    if (!readAt(bytes, peOffset + 4, machine)) throw AlgorithmError("truncated PE header");
    if (machine == 0x014c) m_bits = 32;       // IMAGE_FILE_MACHINE_I386
    else if (machine == 0x8664) m_bits = 64;  // IMAGE_FILE_MACHINE_AMD64
    else throw AlgorithmError("unsupported machine type (only x86/x64 DLLs can be evaluated)");
    readExports(bytes, peOffset);
}

void DllFile::readExports(const std::vector<uint8_t>& bytes, uint32_t peOffset) {
    uint16_t sectionCount = 0, optionalSize = 0, magic = 0;
    if (!readAt(bytes, peOffset + 6, sectionCount) || !readAt(bytes, peOffset + 20, optionalSize)) return;
    const size_t optionalHeader = peOffset + 24;
    if (!readAt(bytes, optionalHeader, magic)) return;
    const size_t directory = optionalHeader + (magic == 0x20b ? 112 : 96);  // 데이터 디렉터리 0번 = export 표
    uint32_t exportRva = 0;
    if (!readAt(bytes, directory, exportRva) || exportRva == 0) return;

    // RVA(메모리 주소)를 파일 위치로 바꾼다: 그 주소를 담은 섹션을 찾는다
    const size_t sectionTable = optionalHeader + optionalSize;
    auto toFileOffset = [&](uint32_t rva) -> size_t {
        for (uint16_t i = 0; i < sectionCount; ++i) {
            uint32_t va = 0, virtualSize = 0, raw = 0, rawSize = 0;
            const size_t s = sectionTable + 40 * i;
            if (!readAt(bytes, s + 8, virtualSize) || !readAt(bytes, s + 12, va) || !readAt(bytes, s + 16, rawSize) ||
                !readAt(bytes, s + 20, raw))
                return 0;
            if (rva >= va && rva < va + std::max(virtualSize, rawSize)) return raw + (rva - va);
        }
        return 0;
    };
    const size_t exportTable = toFileOffset(exportRva);
    uint32_t nameCount = 0, namesRva = 0;
    if (!exportTable || !readAt(bytes, exportTable + 24, nameCount) || !readAt(bytes, exportTable + 32, namesRva)) return;
    const size_t nameTable = toFileOffset(namesRva);
    for (uint32_t i = 0; nameTable && i < nameCount && i < 10000; ++i) {
        uint32_t nameRva = 0;
        if (!readAt(bytes, nameTable + 4 * i, nameRva)) break;
        size_t pos = toFileOffset(nameRva);
        if (!pos) continue;
        std::string name;
        while (pos < bytes.size() && bytes[pos] && name.size() < 256) name += static_cast<char>(bytes[pos++]);
        m_exports.push_back(name);
    }
}

bool DllFile::hasExport(const std::string& name) const {
    for (const std::string& e : m_exports)
        if (e == name || e.rfind("_" + name + "@", 0) == 0 || e.rfind(name + "@", 0) == 0) return true;
    return false;
}

std::vector<std::string> DllFile::missingKisaFunctions() const {
    std::vector<std::string> missing;
    for (const std::string& f : kisaFunctions())
        if (!hasExport(f)) missing.push_back(f);
    return missing;
}

const std::vector<std::string>& DllFile::kisaFunctions() {
    static const std::vector<std::string> names = {"KISA_Enroll", "KISA_Attempt", "KISA_Compare"};
    return names;
}

}  // namespace fpe

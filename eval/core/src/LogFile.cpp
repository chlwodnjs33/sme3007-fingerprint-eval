#include "eval/LogFile.h"

#include "eval/Errors.h"

namespace fpe {

void LogFile::open(const fs::path& path, const std::string& header) {
    m_file.open(path, std::ios::binary | std::ios::trunc);
    if (!m_file) throw FileError("cannot create " + toUtf8(path));
    m_file << "\xEF\xBB\xBF" << header << '\n';  // BOM: 엑셀이 UTF-8 CSV를 바르게 연다
    m_file.flush();
}

void LogFile::writeLine(const std::string& line) {
    std::lock_guard<std::mutex> lock(m_mutex);  // 이 블록이 끝나면 자동으로 잠금 해제
    if (!m_file) return;
    m_file << line << '\n';
    m_file.flush();
}

}  // namespace fpe

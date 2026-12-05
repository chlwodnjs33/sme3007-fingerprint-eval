// 줄 단위로 쓰는 로그 파일 하나. 여러 워커 스레드가 동시에 써도 안전하다.
// 한 줄마다 바로 디스크에 쓰므로 평가 프로그램이 갑자기 꺼져도 그때까지의 로그는 남는다.
#pragma once
#include <fstream>
#include <mutex>
#include <string>

#include "eval/Util.h"

namespace fpe {

class LogFile {
public:
    void open(const fs::path& path, const std::string& header);  // 실패하면 FileError
    void writeLine(const std::string& line);

private:
    std::ofstream m_file;
    std::mutex m_mutex;  // 한 번에 한 스레드만 쓰도록
};

}  // namespace fpe

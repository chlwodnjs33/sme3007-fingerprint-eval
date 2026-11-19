// 평가 로그 파일 3종을 쓴다. 여러 워커 스레드가 동시에 써도 안전하다.
//   logs/extract.csv : KISA_Enroll / KISA_Attempt 호출마다 한 줄
//   logs/compare.csv : KISA_Compare 호출마다 한 줄
//   logs/events.log  : 진행 상황, 경고, 오류
// 한 줄마다 바로 디스크에 쓰므로 평가 프로그램이 갑자기 꺼져도 그때까지의 로그는 남는다.
#pragma once
#include <fstream>
#include <mutex>
#include <string>

#include "eval/Database.h"
#include "eval/RunResult.h"

namespace fpe {

// 줄 단위로 쓰는 로그 파일 하나
class LogFile {
public:
    void open(const fs::path& path, const std::string& header);  // 실패하면 FileError
    void writeLine(const std::string& line);

private:
    std::ofstream m_file;
    std::mutex m_mutex;  // 한 번에 한 스레드만 쓰도록
};

class RunLogger {
public:
    RunLogger(const fs::path& logDir, const Database& db, const Plan& plan);  // 파일을 만들 수 없으면 FileError

    void extract(const ExtractRecord& record);
    void compare(const CompareRecord& record);
    void event(LogEvent::Level level, const std::string& text);

private:
    const Database& m_db;
    const Plan& m_plan;
    LogFile m_extractLog, m_compareLog, m_eventLog;
};

}  // namespace fpe

#include "eval/RunLogger.h"

#include "eval/Csv.h"
#include "eval/Errors.h"

namespace fpe {

// ------------------------------------------------------------------ LogFile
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

// ------------------------------------------------------------------ RunLogger
RunLogger::RunLogger(const fs::path& logDir, const Database& db, const Plan& plan) : m_db(db), m_plan(plan) {
    try {
        m_extractLog.open(logDir / "extract.csv",
                          "time,function,sample,status,return,size,error_code,error_message,algo_ms,wall_ms,flags,detail,worker,source");
        m_compareLog.open(logDir / "compare.csv",
                          "order,kind,enroll,probe,status,outcome,return,score,raw_score,error_code,error_message,algo_ms,wall_ms,"
                          "flags,detail,worker,source");
        m_eventLog.open(logDir / "events.log", "# fpeval event log");
    } catch (const FileError&) {
        throw FileError("cannot create log files in " + toUtf8(logDir.parent_path()));
    }
}

void RunLogger::extract(const ExtractRecord& r) {
    CsvLine line;
    line << nowIso() << r.functionName() << m_db.sample(r.sample).id << toString(r.status) << r.ret << r.size << r.errorCode
         << r.message << formatDouble(r.algoMs, 3) << formatDouble(r.wallMs, 3) << r.flags << r.detail << r.worker
         << (r.reused ? "reused" : "run");
    m_extractLog.writeLine(line.str());
}

void RunLogger::compare(const CompareRecord& r) {
    const Comparison& c = m_plan.comparisons[r.planIndex];
    CsvLine line;
    line << r.planIndex << (c.genuine ? 'G' : 'I') << m_db.sample(c.enroll).id << m_db.sample(c.probe).id << toString(r.status)
         << toCode(r.outcome) << r.ret << formatDouble(r.score, 6) << formatDouble(r.rawScore, 9) << r.errorCode << r.message
         << formatDouble(r.algoMs, 3) << formatDouble(r.wallMs, 3) << r.flags << r.detail << r.worker
         << (r.reused ? "reused" : "run");
    m_compareLog.writeLine(line.str());
}

void RunLogger::event(LogEvent::Level level, const std::string& text) {
    const char* tag = level == LogEvent::Level::Error ? " [ERROR] " : level == LogEvent::Level::Warning ? " [WARN] " : " [INFO] ";
    m_eventLog.writeLine(nowIso() + tag + text);
}

}  // namespace fpe

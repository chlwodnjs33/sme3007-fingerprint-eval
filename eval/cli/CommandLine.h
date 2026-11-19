// FpEvalCli 명령줄 인자 해석.
#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "eval/RunResult.h"

// 사용법이 잘못되었을 때 던지는 예외 (main에서 사용법을 보여 주고 종료 코드 2)
class UsageError : public std::runtime_error {
public:
    explicit UsageError(const std::string& message) : std::runtime_error(message) {}
};

struct CommandLine {
    enum class Mode { NewRun, Retry, LoadReport } mode = Mode::NewRun;

    fpe::RunConfig config;  // --dll, --itype, --out, --workers, 제한 시간, 점수 정책, 템플릿 폴더
    std::string database;   // --db
    std::string preset = "fvc";
    std::string planFile;   // --plan
    std::string range;      // --range a-b
    uint64_t seed = 20261118;
    bool seedGiven = false, workersGiven = false, extractTimeoutGiven = false, compareTimeoutGiven = false;
    std::string reportFormats = "html,docx";
    std::string runFolder;  // --retry / --load 의 대상
    std::string retryStatuses = "timeout,crash,host";

    static CommandLine parse(const std::vector<std::string>& args);  // 잘못되면 UsageError
    static const char* usage();
    std::vector<fpe::CallStatus> retryStatusList() const;
};

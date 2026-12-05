// FpEvalCli 명령줄 인자 해석.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "UsageError.h"
#include "eval/Plan.h"
#include "eval/RunResult.h"

struct CommandLine {
    enum class Mode { NewRun, Retry, LoadReport } mode = Mode::NewRun;

    fpe::RunConfig config;  // --dll, --itype, --out, --workers, 제한 시간, 점수 정책, 템플릿 폴더
    std::string database;   // --db
    std::string preset = "fvc";
    std::string planFile;   // --plan
    std::string range;      // --range a-b
    uint64_t seed = fpe::PlanRules::kDefaultSeed;
    bool seedGiven = false, workersGiven = false, extractTimeoutGiven = false, compareTimeoutGiven = false;
    std::string reportFormats = "html,docx";
    std::string runFolder;  // --retry / --load 의 대상
    std::string retryStatuses = "timeout,crash,host";

    static CommandLine parse(const std::vector<std::string>& args);  // 잘못되면 UsageError
    static const char* usage();
    std::vector<fpe::CallStatus> retryStatusList() const;
};

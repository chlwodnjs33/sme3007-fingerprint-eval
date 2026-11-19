// 평가 결과 폴더(run_<시각>) 다루기: 폴더 이름 정하기, run.ini 저장, 지난 평가 불러오기.
//
//   run_20261118_101500/
//     plan.csv      실행한 시험 계획 (실행 순서 포함)
//     run.ini       설정과 요약 (다시 불러오기에 필요한 정보)
//     logs/         extract.csv, compare.csv, events.log
//     templates/    알고리즘 생성물 (템플릿 폴더를 따로 고르지 않은 경우)
//     report/       리포트
#pragma once
#include <memory>

#include "eval/Database.h"
#include "eval/Plan.h"
#include "eval/RunResult.h"

namespace fpe {

// 불러온 평가 하나 (DB와 계획도 함께 복원한다)
struct LoadedRun {
    std::shared_ptr<Database> db;
    std::shared_ptr<Plan> plan;
    std::shared_ptr<RunResult> result;
};

class RunFolder {
public:
    RunFolder() = delete;

    // base 안의 새 폴더 경로 run_<시각> (같은 이름이 있으면 _2, _3 ...)
    static fs::path uniquePath(const fs::path& base);

    // run.ini 저장. state: "running" / "finished" / "cancelled"
    static void writeInfo(const RunResult& result, const Database& db, const Plan& plan, const char* state);

    // 지난 평가를 불러온다. DB는 run.ini에 적힌 경로(옮겼다면 dbOverride)에서 다시 읽는다.
    // 실패하면 EvalError (또는 그 파생 예외).
    static LoadedRun load(const fs::path& runDir, const fs::path& dbOverride = {});

private:
    static void loadLogs(const fs::path& runDir, const Database& db, RunResult& result);
};

}  // namespace fpe

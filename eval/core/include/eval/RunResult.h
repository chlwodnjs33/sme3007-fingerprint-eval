// 평가 한 번의 설정(RunConfig)과 결과(RunResult), 진행 상황(Progress).
#pragma once
#include <string>
#include <vector>

#include "eval/CallRecord.h"
#include "eval/Metrics.h"
#include "eval/Plan.h"

namespace fpe {

// 소수 넷째 자리 이상의 점수를 어떻게 다룰지 (K-NBTC: 그런 점수는 비교 거부)
enum class ScorePolicy { RejectExtraDecimals, RoundTo3, AcceptAsIs };
const char* toString(ScorePolicy policy);  // 리포트에 쓰는 한국어 설명
const char* toKey(ScorePolicy policy);     // run.ini 용 "reject" / "round" / "accept"
ScorePolicy scorePolicyFromKey(const std::string& key);

struct RunConfig {
    fs::path dll;
    int iType = 1;
    int imageWidth = 0, imageHeight = 0;  // 센서 크기 (RAW 영상에 필요)
    int workers = 4;                      // 동시에 실행할 알고리즘 프로세스 수
    int extractTimeoutMs = 15000;
    int compareTimeoutMs = 5000;
    ScorePolicy scorePolicy = ScorePolicy::RejectExtraDecimals;
    MetricOptions metricOptions;
    fs::path outputDir;    // 평가 결과(로그·계획·리포트) 폴더. 안에 run_<시각> 폴더가 만들어진다
    fs::path templateDir;  // 알고리즘 생성물(템플릿) 폴더. 비어 있으면 <run>/templates
    bool saveTemplates = true;
};

struct RunResult {
    RunConfig config;
    fs::path runDir, templateDir;
    std::string dllSha256, hostInfo, startedAt, finishedAt;
    int dllBits = 0;
    double elapsedSec = 0;
    bool cancelled = false, completed = false;
    int workerRestarts = 0;
    std::string parentRun;  // 재수행이면 원래 평가 폴더
    std::vector<ExtractRecord> enrolls;   // 영상 번호로 찾는다 (계획에 있는 것만 사용)
    std::vector<ExtractRecord> attempts;  // 영상 번호로 찾는다
    std::vector<CompareRecord> compares;  // Plan::comparisons 와 같은 순서

    // 기록으로 지표 계산 입력을 만든다 (중단된 평가는 끝난 비교만)
    std::vector<ScoredAttempt> scoredAttempts(const Plan& plan) const;
    TemplateCounts templateCounts(const Plan& plan) const;
    Metrics metrics(const Plan& plan) const;  // config.metricOptions 를 적용
};

struct Progress {
    enum class Phase { Preparing, Extracting, Comparing, Finishing, Done } phase = Phase::Preparing;
    size_t done = 0, total = 0;  // 현재 단계 안에서
    size_t overallDone = 0, overallTotal = 0;
    // failed: 성공하지 못한 호출 전체 (시간 초과 · 충돌 · 출력 불일치 · 미수행 포함)
    // failReturns: 그중 알고리즘이 스스로 실패를 돌려준 호출(CallStatus::Fail)만
    size_t ok = 0, failed = 0, failReturns = 0, timeouts = 0, crashes = 0, mismatches = 0;
    double elapsedSec = 0, etaSec = -1, perSecond = 0;
    int workersAlive = 0;
};

struct LogEvent {
    enum class Level { Info, Warning, Error } level = Level::Info;
    std::string text;
};

}  // namespace fpe

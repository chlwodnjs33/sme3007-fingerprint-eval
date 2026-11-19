// 시험 계획을 알고리즘 DLL로 실행한다 (N개의 격리 프로세스로 병렬 수행).
//
//   1) 결과 폴더와 로그 파일을 만든다
//   2) 알고리즘 프로세스(AlgoWorker)를 띄운다
//   3) 템플릿 추출: KISA_Enroll / KISA_Attempt (두 종류를 섞은 무작위 순서)
//   4) 비교: KISA_Compare (계획의 무작위 순서)
//   5) run.ini를 마무리하고 결과(RunResult)를 돌려준다
// 실제 작업은 Evaluation.cpp 안의 EvaluationSession 클래스가 단계별 멤버 함수로 나누어 수행한다.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "eval/CancelToken.h"
#include "eval/Database.h"
#include "eval/Plan.h"
#include "eval/RunResult.h"

namespace fpe {

class Evaluation {
public:
    using ProgressCallback = std::function<void(const Progress&)>;
    using LogCallback = std::function<void(const LogEvent&)>;

    Evaluation(const Database& db, const Plan& plan, RunConfig config);

    // 평가를 끝까지 실행한다 (블로킹: 백그라운드 스레드에서 부를 것).
    // 콜백은 워커 스레드에서 호출된다. 시작할 수 없으면(폴더, 호스트, DLL 로드 실패) EvalError.
    RunResult run(ProgressCallback onProgress = {}, LogCallback onLog = {});

    // 다른 스레드에서 불러도 안전하다. 실행 중인 알고리즘 프로세스를 즉시 종료한다.
    void cancel() { m_cancel.cancel(); }

    // 재수행 모드: 이전 평가(같은 DB와 계획)에서 statuses 상태였던 호출(과 실행되지 않은 호출)만 다시 실행하고,
    // 나머지(성공한 템플릿 포함)는 그대로 가져온다.
    void setRetry(std::shared_ptr<const RunResult> previous, std::vector<CallStatus> statuses);

    // 실행 전 점검: DLL 비트 수와 필수 함수, 실행 호스트, 영상 읽기와 크기. 문제 목록을 돌려준다.
    static std::vector<std::string> preflight(const Database& db, const Plan& plan, const RunConfig& config);

private:
    friend class EvaluationSession;  // [friend 클래스] 실행 담당 클래스가 설정 멤버를 직접 읽는다

    const Database& m_db;
    const Plan& m_plan;
    RunConfig m_config;
    CancelToken m_cancel;
    std::shared_ptr<const RunResult> m_previous;  // 재수행 모드의 이전 결과
    std::vector<CallStatus> m_retryStatuses;
};

}  // namespace fpe

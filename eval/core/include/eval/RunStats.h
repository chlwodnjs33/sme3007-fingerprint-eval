// 실행 기록으로 구한 시간·템플릿 크기 통계 (명세: Enrollment time, Matching time, Template size).
#pragma once
#include "eval/Accumulator.h"
#include "eval/Plan.h"
#include "eval/RunResult.h"

namespace fpe {

struct RunStats {
    Accumulator<double> enrollMs, attemptMs;                     // 템플릿 추출 시간
    Accumulator<double> matchMs, matchGenuineMs, matchImpostorMs;  // 비교 시간 (전체/본인/타인)
    Accumulator<int> enrollSize, attemptSize;                    // 성공한 템플릿 크기

    static RunStats from(const Plan& plan, const RunResult& run);
};

}  // namespace fpe

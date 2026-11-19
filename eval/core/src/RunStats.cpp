#include "eval/RunStats.h"

namespace fpe {

namespace {
// 알고리즘 함수가 실제로 끝까지 실행된 호출인지 (시간 통계에 넣을지)
bool functionReturned(CallStatus s) { return s == CallStatus::Ok || s == CallStatus::Fail || s == CallStatus::Mismatch; }
}  // namespace

RunStats RunStats::from(const Plan& plan, const RunResult& run) {
    RunStats s;
    for (int i : plan.enrollSamples) {
        const ExtractRecord& r = run.enrolls[i];
        if (!r.done) continue;
        if (functionReturned(r.status)) s.enrollMs += r.algoMs;  // [연산자 오버로딩] Accumulator::operator+=
        if (r.ok()) s.enrollSize += r.size;
    }
    for (int i : plan.probeSamples) {
        const ExtractRecord& r = run.attempts[i];
        if (!r.done) continue;
        if (functionReturned(r.status)) s.attemptMs += r.algoMs;
        if (r.ok()) s.attemptSize += r.size;
    }
    for (size_t i = 0; i < run.compares.size(); ++i) {
        const CompareRecord& r = run.compares[i];
        if (!r.done || !functionReturned(r.status)) continue;
        s.matchMs += r.algoMs;
        (plan.comparisons[i].genuine ? s.matchGenuineMs : s.matchImpostorMs) += r.algoMs;
    }
    return s;
}

}  // namespace fpe

#include "eval/RunResult.h"

#include "eval/MetricsCalculator.h"

namespace fpe {

const char* toString(ScorePolicy policy) {
    switch (policy) {
        case ScorePolicy::RejectExtraDecimals: return "소수 넷째 자리 이상이 있는 점수는 비교 거부 (K-NBTC)";
        case ScorePolicy::RoundTo3: return "점수를 소수 셋째 자리로 반올림해 사용";
        case ScorePolicy::AcceptAsIs: return "반환된 점수를 그대로 사용";
    }
    return "?";
}

const char* toKey(ScorePolicy policy) {
    return policy == ScorePolicy::RoundTo3 ? "round" : policy == ScorePolicy::AcceptAsIs ? "accept" : "reject";
}

ScorePolicy scorePolicyFromKey(const std::string& key) {
    if (key == "round") return ScorePolicy::RoundTo3;
    if (key == "accept") return ScorePolicy::AcceptAsIs;
    return ScorePolicy::RejectExtraDecimals;
}

std::vector<ScoredAttempt> RunResult::scoredAttempts(const Plan& plan) const {
    std::vector<ScoredAttempt> attemptsOut;
    attemptsOut.reserve(compares.size());
    for (size_t i = 0; i < compares.size() && i < plan.comparisons.size(); ++i) {
        const CompareRecord& r = compares[i];
        if (r.done) attemptsOut.push_back({plan.comparisons[i].genuine, r.outcome, r.score});
    }
    return attemptsOut;
}

TemplateCounts RunResult::templateCounts(const Plan& plan) const {
    TemplateCounts c;
    for (int s : plan.enrollSamples)
        if (enrolls[s].done) ++c.enrolled, c.enrollFailed += !enrolls[s].ok();
    for (int s : plan.probeSamples)
        if (attempts[s].done) ++c.probes, c.probeFailed += !attempts[s].ok();
    return c;
}

Metrics RunResult::metrics(const Plan& plan) const {
    return MetricsCalculator(config.metricOptions).compute(scoredAttempts(plan), templateCounts(plan));
}

}  // namespace fpe

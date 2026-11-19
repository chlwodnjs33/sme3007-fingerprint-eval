#include "eval/RunResult.h"

#include "eval/MetricsCalculator.h"

namespace fpe {

const char* toString(ScorePolicy policy) {
    switch (policy) {
        case ScorePolicy::RejectExtraDecimals: return "reject scores with more than 3 decimals (K-NBTC)";
        case ScorePolicy::RoundTo3: return "round scores to 3 decimals";
        case ScorePolicy::AcceptAsIs: return "accept scores as returned";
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

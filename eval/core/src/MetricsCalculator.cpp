#include "eval/MetricsCalculator.h"

#include <algorithm>

namespace fpe {

namespace {
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
}

MetricsCalculator::MetricsCalculator(const MetricOptions& options)
    : m_options(options), m_eer(EerEstimator::create(options.eerMethod)) {}

std::vector<ErrorPoint> MetricsCalculator::errorCurve(const std::vector<double>& gen, const std::vector<double>& imp,
                                                      double genuineTotal, double impostorTotal, double genuineFailures) {
    std::vector<double> thresholds(gen);
    thresholds.insert(thresholds.end(), imp.begin(), imp.end());
    std::sort(thresholds.begin(), thresholds.end());
    thresholds.erase(std::unique(thresholds.begin(), thresholds.end()), thresholds.end());
    if (!thresholds.empty()) {
        thresholds.push_back(std::nextafter(thresholds.back(), std::numeric_limits<double>::infinity()));
    } else if (genuineTotal > 0 || impostorTotal > 0) {
        // 성공한 비교가 하나도 없어도 계획된 시도는 있다: 어느 임계값에서나 FMR = 0, FNMR = 실패 / N_G 이므로
        // 점 하나로 남겨 둔다 (ZeroFMR, FMR100 등이 "100%"로 나온다. 교차점이 없으므로 EER은 N/A).
        thresholds.push_back(0.0);
    }

    std::vector<ErrorPoint> curve;
    curve.reserve(thresholds.size());
    for (double t : thresholds) {
        // 점수 목록이 정렬되어 있으므로 이진 탐색으로 개수를 센다
        const double impostorAccepted = static_cast<double>(imp.end() - std::lower_bound(imp.begin(), imp.end(), t));
        const double genuineRejected = static_cast<double>(std::lower_bound(gen.begin(), gen.end(), t) - gen.begin());
        curve.push_back({t, impostorTotal > 0 ? impostorAccepted / impostorTotal : kNaN,
                         genuineTotal > 0 ? (genuineFailures + genuineRejected) / genuineTotal : kNaN});
    }
    return curve;
}

OperatingPoint MetricsCalculator::lowestFnmrAtFmr(const std::vector<ErrorPoint>& curve, double fmrLimit) {
    OperatingPoint op;
    for (const ErrorPoint& p : curve)
        if (p.fmr <= fmrLimit + 1e-12 && (!op.defined() || p.fnmr < op.value)) op.value = p.fnmr, op.threshold = p.t;
    return op;
}

OperatingPoint MetricsCalculator::lowestFmrAtZeroFnmr(const std::vector<ErrorPoint>& curve) {
    OperatingPoint op;
    for (const ErrorPoint& p : curve)
        if (p.fnmr <= 1e-12 && (!op.defined() || p.fmr < op.value)) op.value = p.fmr, op.threshold = p.t;
    return op;
}

void MetricsCalculator::countAttempts(const std::vector<ScoredAttempt>& attempts, Metrics& m) const {
    for (const ScoredAttempt& a : attempts) {
        // 본인/타인에 따라 같은 이름의 다른 카운터를 쓴다 (참조로 골라 둔다)
        size_t& total = a.genuine ? m.nG : m.nI;
        size_t& enrollFail = a.genuine ? m.nGEF : m.nIEF;
        size_t& matchFail = a.genuine ? m.nGMF : m.nIMF;
        size_t& attempted = a.genuine ? m.nGAttempted : m.nIAttempted;
        size_t& ok = a.genuine ? m.nGOk : m.nIOk;
        ++total;
        switch (a.outcome) {
            case AttemptOutcome::Ok:
                ++attempted, ++ok;
                (a.genuine ? m.genuineScores : m.impostorScores).push_back(a.score);
                break;
            case AttemptOutcome::EnrollFailure: ++enrollFail; break;
            case AttemptOutcome::ProbeFailure:
                if (m_options.probeFailure == MetricOptions::ProbeFailure::AsEnrollFailure) ++enrollFail;
                else ++matchFail;
                break;
            case AttemptOutcome::MatchFailure: ++attempted, ++matchFail; break;
        }
    }
}

Metrics MetricsCalculator::compute(const std::vector<ScoredAttempt>& attempts, const TemplateCounts& t) const {
    Metrics m;
    m.nEnroll = t.enrolled;
    m.nEnrollFail = t.enrollFailed;
    m.nProbe = t.probes;
    m.nProbeFail = t.probeFailed;
    m.fte = t.enrolled ? double(t.enrollFailed) / t.enrolled : 0;
    m.fta = t.probes ? double(t.probeFailed) / t.probes : 0;

    countAttempts(attempts, m);
    std::sort(m.genuineScores.begin(), m.genuineScores.end());
    std::sort(m.impostorScores.begin(), m.impostorScores.end());

    // REJ: 실제로 수행한 비교 중 실패 비율 (수행하지 못한 비교는 분자·분모 모두에서 빠진다)
    const size_t genuineMatchFail = m.nGAttempted - m.nGOk, impostorMatchFail = m.nIAttempted - m.nIOk;
    // 비교를 한 번도 하지 못했으면(모든 등록 실패 등) 비율을 정할 수 없으므로 N/A(NaN)
    m.rejGenuine = m.nGAttempted ? double(genuineMatchFail) / m.nGAttempted : kNaN;
    m.rejImpostor = m.nIAttempted ? double(impostorMatchFail) / m.nIAttempted : kNaN;

    // 명세: FNMR의 분자에는 점수를 얻지 못한 모든 본인 시도가 들어간다
    m.curve = errorCurve(m.genuineScores, m.impostorScores, double(m.nG), double(m.nI), double(m.nGEF + m.nGMF));
    m.curveStar = errorCurve(m.genuineScores, m.impostorScores, double(m.nGOk), double(m.nIOk), 0.0);
    m.eer = m_eer->estimate(m.curve);  // [동적 바인딩] 고른 방법의 estimate()가 호출된다
    m.eerStar = m_eer->estimate(m.curveStar);

    m.zeroFmr = lowestFnmrAtFmr(m.curve, 0.0);
    m.fmr100 = lowestFnmrAtFmr(m.curve, 0.01);
    m.fmr1000 = lowestFnmrAtFmr(m.curve, 0.001);
    m.fmr10000 = lowestFnmrAtFmr(m.curve, 0.0001);
    m.zeroFnmr = lowestFmrAtZeroFnmr(m.curve);
    return m;
}

}  // namespace fpe

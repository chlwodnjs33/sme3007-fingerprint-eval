// 비교 결과 목록으로 명세의 모든 성능 지표를 계산한다.
#pragma once
#include <memory>
#include <vector>

#include "eval/EerEstimator.h"
#include "eval/Metrics.h"

namespace fpe {

class MetricsCalculator {
public:
    explicit MetricsCalculator(const MetricOptions& options = {});

    Metrics compute(const std::vector<ScoredAttempt>& attempts, const TemplateCounts& templates) const;

    // 임계값 = 관측된 모든 점수 (+ 모두 거부하는 임계값 1개).
    // fmr(t) = (#타인 >= t) / impostorTotal,  fnmr(t) = (genuineFailures + #본인 < t) / genuineTotal
    static std::vector<ErrorPoint> errorCurve(const std::vector<double>& genuine, const std::vector<double>& impostor,
                                              double genuineTotal, double impostorTotal, double genuineFailures);

private:
    void countAttempts(const std::vector<ScoredAttempt>& attempts, Metrics& m) const;
    static OperatingPoint lowestFnmrAtFmr(const std::vector<ErrorPoint>& curve, double fmrLimit);
    static OperatingPoint lowestFmrAtZeroFnmr(const std::vector<ErrorPoint>& curve);

    MetricOptions m_options;
    std::unique_ptr<EerEstimator> m_eer;  // 사용자가 고른 EER 계산 방법
};

}  // namespace fpe

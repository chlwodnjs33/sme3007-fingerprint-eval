// EER 계산: FNMR(t)와 FMR(t)의 교차점을 선형 보간한다. 교차 구간이 없으면 FVC 방식(기반 클래스)을 쓴다.
#pragma once
#include "eval/FvcEerEstimator.h"

namespace fpe {

class InterpolatedEerEstimator final : public FvcEerEstimator {
public:
    EerResult estimate(const std::vector<ErrorPoint>& curve) const override;
    std::string name() const override { return "선형 보간"; }
};

}  // namespace fpe

// EER 계산: 명세(FVC)의 t1/t2 추정.
//   t1 = max{t | FNMR(t) <= FMR(t)},  t2 = min{t | FNMR(t) >= FMR(t)}
//   EER = (EER_low + EER_high) / 2  (정확히 같은 t가 있으면 그 값)
#pragma once
#include "eval/EerEstimator.h"

namespace fpe {

class FvcEerEstimator : public EerEstimator {
public:
    EerResult estimate(const std::vector<ErrorPoint>& curve) const override;
    std::string name() const override { return "FVC 추정(t1, t2)"; }
};

}  // namespace fpe

#include "eval/EerEstimator.h"

#include "eval/FvcEerEstimator.h"
#include "eval/InterpolatedEerEstimator.h"

namespace fpe {

std::unique_ptr<EerEstimator> EerEstimator::create(MetricOptions::EerMethod method) {
    if (method == MetricOptions::EerMethod::Interpolated) return std::make_unique<InterpolatedEerEstimator>();
    return std::make_unique<FvcEerEstimator>();
}

EerResult EerEstimator::exactAt(const ErrorPoint& p) {
    EerResult r;
    r.exact = true;
    r.eer = r.low = r.high = p.fmr;
    r.t1 = r.t2 = p.t;
    return r;
}

}  // namespace fpe

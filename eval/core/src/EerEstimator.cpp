#include "eval/EerEstimator.h"

#include <algorithm>

namespace fpe {

std::unique_ptr<EerEstimator> EerEstimator::create(MetricOptions::EerMethod method) {
    if (method == MetricOptions::EerMethod::Interpolated) return std::make_unique<InterpolatedEerEstimator>();
    return std::make_unique<FvcEerEstimator>();
}

namespace {
EerResult exactAt(const ErrorPoint& p) {
    EerResult r;
    r.exact = true;
    r.eer = r.low = r.high = p.fmr;
    r.t1 = r.t2 = p.t;
    return r;
}
}  // namespace

EerResult FvcEerEstimator::estimate(const std::vector<ErrorPoint>& c) const {
    EerResult r;
    if (c.size() < 2) return r;
    const size_t last = c.size() - 1;  // 마지막 점은 "모두 거부"용으로 덧붙인 임계값이라 관측 점수가 아니다

    for (size_t i = 0; i < last; ++i)  // 정확히 만나는 점이 있으면 그 값
        if (c[i].fnmr == c[i].fmr) return exactAt(c[i]);

    int i1 = -1, i2 = -1;
    for (size_t i = 0; i < last; ++i) {
        if (c[i].fnmr <= c[i].fmr) i1 = static_cast<int>(i);              // 조건을 만족하는 가장 큰 t
        if (i2 < 0 && c[i].fnmr >= c[i].fmr) i2 = static_cast<int>(i);  // 조건을 만족하는 가장 작은 t
    }
    if (i1 < 0 && i2 < 0) return r;
    if (i1 < 0) i1 = i2;  // 어디서나 FNMR > FMR (실패가 많은 경우): 한쪽 끝으로
    if (i2 < 0) i2 = i1;
    const ErrorPoint& a = c[i1];
    const ErrorPoint& b = c[i2];
    r.t1 = a.t;
    r.t2 = b.t;
    if (a.fnmr + a.fmr <= b.fnmr + b.fmr) r.low = a.fnmr, r.high = a.fmr;
    else r.low = b.fmr, r.high = b.fnmr;
    r.eer = 0.5 * (r.low + r.high);
    return r;
}

EerResult InterpolatedEerEstimator::estimate(const std::vector<ErrorPoint>& c) const {
    for (size_t i = 0; i + 1 < c.size(); ++i) {
        const double d0 = c[i].fnmr - c[i].fmr, d1 = c[i + 1].fnmr - c[i + 1].fmr;  // t가 커지면 증가
        if (d0 == 0) return exactAt(c[i]);
        if (d0 < 0 && d1 > 0) {  // 이 구간에서 부호가 바뀐다: 직선으로 이어 교차점을 구한다
            const double a = d0 / (d0 - d1);
            const double fmr = c[i].fmr + a * (c[i + 1].fmr - c[i].fmr);
            const double fnmr = c[i].fnmr + a * (c[i + 1].fnmr - c[i].fnmr);
            EerResult r;
            r.t1 = c[i].t;
            r.t2 = c[i + 1].t;
            r.low = std::min(fmr, fnmr);
            r.high = std::max(fmr, fnmr);
            r.eer = 0.5 * (fmr + fnmr);
            return r;
        }
    }
    return FvcEerEstimator::estimate(c);  // 교차 구간이 없으면 기반 클래스의 방법으로
}

}  // namespace fpe

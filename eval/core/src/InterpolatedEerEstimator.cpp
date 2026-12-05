#include "eval/InterpolatedEerEstimator.h"

#include <algorithm>

namespace fpe {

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

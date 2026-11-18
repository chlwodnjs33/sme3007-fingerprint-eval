#include "eval/metrics.h"

#include <algorithm>

namespace fpe {

namespace {
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// Error curve over thresholds T = distinct scores, plus one threshold above the maximum (everything rejected).
// fmr(t) = (#impostor >= t) / dI,   fnmr(t) = (baseG + #genuine < t) / dG
std::vector<ErrorPoint> errorCurve(const std::vector<double>& gen, const std::vector<double>& imp, double dG, double dI,
                                   double baseG) {
    std::vector<double> t(gen);
    t.insert(t.end(), imp.begin(), imp.end());
    std::sort(t.begin(), t.end());
    t.erase(std::unique(t.begin(), t.end()), t.end());
    if (!t.empty()) t.push_back(std::nextafter(t.back(), std::numeric_limits<double>::infinity()));
    std::vector<ErrorPoint> c;
    c.reserve(t.size());
    for (double th : t) {
        const double nImpAccepted = static_cast<double>(imp.end() - std::lower_bound(imp.begin(), imp.end(), th));
        const double nGenRejected = static_cast<double>(std::lower_bound(gen.begin(), gen.end(), th) - gen.begin());
        c.push_back({th, dI > 0 ? nImpAccepted / dI : kNaN, dG > 0 ? (baseG + nGenRejected) / dG : kNaN});
    }
    return c;
}

// lowest FNMR among thresholds with FMR <= limit
OperatingPoint lowestFnmrAtFmr(const std::vector<ErrorPoint>& c, double limit) {
    OperatingPoint op;
    for (const auto& p : c)
        if (p.fmr <= limit + 1e-12 && (!op.defined() || p.fnmr < op.value)) op.value = p.fnmr, op.threshold = p.t;
    return op;
}
}  // namespace

EerResult fvcEer(const std::vector<ErrorPoint>& c) {
    // t1 = max{t | FNMR(t) <= FMR(t)},  t2 = min{t | FNMR(t) >= FMR(t)}   (thresholds = observed scores)
    EerResult r;
    if (c.size() < 2) return r;
    const size_t last = c.size() - 1;  // the extra "reject all" threshold is not an observed score
    int i1 = -1, i2 = -1;
    for (size_t i = 0; i < last; ++i) {
        if (c[i].fnmr <= c[i].fmr) i1 = static_cast<int>(i);
        if (i2 < 0 && c[i].fnmr >= c[i].fmr) i2 = static_cast<int>(i);
    }
    for (size_t i = 0; i < last; ++i)
        if (c[i].fnmr == c[i].fmr) {  // an exact crossing exists
            r.exact = true;
            r.eer = r.low = r.high = c[i].fmr;
            r.t1 = r.t2 = c[i].t;
            return r;
        }
    if (i1 < 0 && i2 < 0) return r;
    if (i1 < 0) i1 = i2;  // FNMR > FMR everywhere (e.g. many failures): degenerate bracket
    if (i2 < 0) i2 = i1;
    const ErrorPoint &a = c[i1], &b = c[i2];
    r.t1 = a.t;
    r.t2 = b.t;
    if (a.fnmr + a.fmr <= b.fnmr + b.fmr) r.low = a.fnmr, r.high = a.fmr;
    else r.low = b.fmr, r.high = b.fnmr;
    r.eer = 0.5 * (r.low + r.high);
    return r;
}

EerResult interpolatedEer(const std::vector<ErrorPoint>& c) {
    EerResult r;
    for (size_t i = 0; i + 1 < c.size(); ++i) {
        const double d0 = c[i].fnmr - c[i].fmr, d1 = c[i + 1].fnmr - c[i + 1].fmr;  // increasing in t
        if (d0 == 0) {
            r.exact = true;
            r.eer = r.low = r.high = c[i].fmr;
            r.t1 = r.t2 = c[i].t;
            return r;
        }
        if (d0 < 0 && d1 > 0) {
            const double a = d0 / (d0 - d1);
            r.t1 = c[i].t;
            r.t2 = c[i + 1].t;
            const double fmr = c[i].fmr + a * (c[i + 1].fmr - c[i].fmr), fnmr = c[i].fnmr + a * (c[i + 1].fnmr - c[i].fnmr);
            r.low = std::min(fmr, fnmr);
            r.high = std::max(fmr, fnmr);
            r.eer = 0.5 * (fmr + fnmr);
            return r;
        }
    }
    return fvcEer(c);
}

Metrics computeMetrics(const std::vector<ScoredAttempt>& attempts, size_t nEnroll, size_t nEnrollFail, size_t nProbe,
                       size_t nProbeFail, const MetricOptions& opt) {
    Metrics m;
    m.nEnroll = nEnroll;
    m.nEnrollFail = nEnrollFail;
    m.nProbe = nProbe;
    m.nProbeFail = nProbeFail;
    m.fte = nEnroll ? double(nEnrollFail) / nEnroll : 0;
    m.fta = nProbe ? double(nProbeFail) / nProbe : 0;

    for (const auto& a : attempts) {
        size_t &n = a.genuine ? m.nG : m.nI, &ef = a.genuine ? m.nGEF : m.nIEF, &mf = a.genuine ? m.nGMF : m.nIMF;
        size_t &att = a.genuine ? m.nGAttempted : m.nIAttempted, &ok = a.genuine ? m.nGOk : m.nIOk;
        ++n;
        switch (a.outcome) {
            case AttemptOutcome::Ok:
                ++att, ++ok;
                (a.genuine ? m.genuineScores : m.impostorScores).push_back(a.score);
                break;
            case AttemptOutcome::EnrollFailure: ++ef; break;
            case AttemptOutcome::ProbeFailure:
                if (opt.probeFailure == MetricOptions::ProbeFailure::AsEnrollFailure) ++ef;
                else ++mf;
                break;
            case AttemptOutcome::MatchFailure: ++att, ++mf; break;
        }
    }
    std::sort(m.genuineScores.begin(), m.genuineScores.end());
    std::sort(m.impostorScores.begin(), m.impostorScores.end());
    // REJ: failures among comparisons that were actually attempted (a probe failure that is counted as a match
    // failure was not attempted either, so it is excluded from both numerator and denominator here)
    const size_t gMatchFail = m.nGAttempted - m.nGOk, iMatchFail = m.nIAttempted - m.nIOk;
    m.rejGenuine = m.nGAttempted ? double(gMatchFail) / m.nGAttempted : 0;
    m.rejImpostor = m.nIAttempted ? double(iMatchFail) / m.nIAttempted : 0;

    // spec: FNMR numerator includes every genuine attempt that produced no score
    m.curve = errorCurve(m.genuineScores, m.impostorScores, double(m.nG), double(m.nI), double(m.nGEF + m.nGMF));
    m.curveStar = errorCurve(m.genuineScores, m.impostorScores, double(m.nGOk), double(m.nIOk), 0.0);
    auto eerOf = [&](const std::vector<ErrorPoint>& c) {
        return opt.eerMethod == MetricOptions::EerMethod::FvcEstimate ? fvcEer(c) : interpolatedEer(c);
    };
    m.eer = eerOf(m.curve);
    m.eerStar = eerOf(m.curveStar);

    m.zeroFmr = lowestFnmrAtFmr(m.curve, 0.0);
    m.fmr100 = lowestFnmrAtFmr(m.curve, 0.01);
    m.fmr1000 = lowestFnmrAtFmr(m.curve, 0.001);
    m.fmr10000 = lowestFnmrAtFmr(m.curve, 0.0001);
    for (const auto& p : m.curve)  // lowest FMR among thresholds with FNMR == 0
        if (p.fnmr <= 1e-12 && (!m.zeroFnmr.defined() || p.fmr < m.zeroFnmr.value))
            m.zeroFnmr.value = p.fmr, m.zeroFnmr.threshold = p.t;
    return m;
}

}  // namespace fpe

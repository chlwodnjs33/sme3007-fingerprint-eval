#include "metrics.h"

#include <algorithm>
#include <cmath>
#include <limits>

Metrics computeMetrics(std::vector<double> gen, std::vector<double> imp) {
    Metrics m;
    m.nGen = static_cast<int>(gen.size());
    m.nImp = static_cast<int>(imp.size());
    if (gen.empty() || imp.empty()) return m;
    std::sort(gen.begin(), gen.end());
    std::sort(imp.begin(), imp.end());

    // Candidate thresholds: every distinct non-negative score, plus one above all.
    std::vector<double> ts;
    for (double s : gen) if (s >= 0) ts.push_back(s);
    for (double s : imp) if (s >= 0) ts.push_back(s);
    std::sort(ts.begin(), ts.end());
    ts.erase(std::unique(ts.begin(), ts.end()), ts.end());
    ts.push_back(ts.empty() ? 1.0 : std::nextafter(ts.back(), 2.0));

    const double NG = double(gen.size()), NI = double(imp.size());
    auto FMR = [&](double t) { return double(imp.end() - std::lower_bound(imp.begin(), imp.end(), t)) / NI; };
    auto FNMR = [&](double t) { return double(std::lower_bound(gen.begin(), gen.end(), t) - gen.begin()) / NG; };

    // FVC EER estimate: t1 = max{t | FNMR<=FMR}, t2 = min{t | FNMR>=FMR}
    double t1 = ts.front(), t2 = ts.back();
    bool has1 = false, has2 = false;
    for (double t : ts) {
        double a = FMR(t), b = FNMR(t);
        if (b <= a) t1 = t, has1 = true;
        if (b >= a && !has2) t2 = t, has2 = true;
    }
    if (!has1) t1 = ts.front();
    if (!has2) t2 = ts.back();
    double fmr1 = FMR(t1), fnmr1 = FNMR(t1), fmr2 = FMR(t2), fnmr2 = FNMR(t2);
    if (fnmr1 + fmr1 <= fmr2 + fnmr2) m.eerLow = fnmr1, m.eerHigh = fmr1, m.eerThreshold = t1;
    else m.eerLow = fmr2, m.eerHigh = fnmr2, m.eerThreshold = t2;
    m.eer = (m.eerLow + m.eerHigh) / 2;

    m.fmr100 = m.fmr1000 = m.fmr10000 = m.zeroFmr = m.zeroFnmr = 1.0;
    for (double t : ts) {
        double a = FMR(t), b = FNMR(t);
        if (a <= 0.01) m.fmr100 = std::min(m.fmr100, b);
        if (a <= 0.001) m.fmr1000 = std::min(m.fmr1000, b);
        if (a <= 0.0001) m.fmr10000 = std::min(m.fmr10000, b);
        if (a == 0) m.zeroFmr = std::min(m.zeroFmr, b);
        if (b == 0) m.zeroFnmr = std::min(m.zeroFnmr, a);
    }
    return m;
}

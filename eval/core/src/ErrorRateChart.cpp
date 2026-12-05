#include "eval/ErrorRateChart.h"

#include <algorithm>
#include <cmath>

namespace fpe {

void ErrorRateChart::drawPlot(Canvas& c, const Frame& f) const {
    const Metrics& m = m_metrics;
    double lo = 0, hi = 1;
    for (const ErrorPoint& p : m.curve) lo = std::min(lo, p.t), hi = std::max(hi, std::min(p.t, 1.0e6));
    auto X = [&](double t) { return f.x0 + (std::clamp(t, lo, hi) - lo) / (hi - lo) * (f.x1 - f.x0); };
    auto Y = [&](double rate) { return f.y1 - rate * (f.y1 - f.y0); };
    auto clampRate = [](double v) { return std::clamp(v, 0.0, 1.0); };

    for (int k = 0; k <= 5; ++k) {
        if (k > 0 && k < 5) c.line(f.x0, Y(k / 5.0), f.x1, Y(k / 5.0), kGrid, 0.6);
        c.text(f.x0 - 7, Y(k / 5.0) + 4, std::to_string(k * 20) + "%", kTickSize, kAxis, HAlign::Right);
    }
    const double xStep = niceStep(hi - lo, 10);
    const int xDecimals = decimalsFor(xStep);
    for (long long i = static_cast<long long>(std::ceil(lo / xStep - 1e-9)); i * xStep <= hi + 1e-9; ++i)
        c.text(X(i * xStep), f.y1 + 19, tickLabel(i * xStep, xDecimals), kTickSize, kAxis, HAlign::Center);

    // 계단 곡선: 이웃한 두 임계값 사이에서 FMR(t), FNMR(t)는 일정하다
    std::vector<Point> fmrLine, fnmrLine;
    double prevFmr = std::nan(""), prevFnmr = std::nan("");
    if (!m.curve.empty()) {
        fmrLine.push_back({X(lo), Y(1.0 * m.nIOk / std::max<size_t>(1, m.nI))});
        fnmrLine.push_back({X(lo), Y(clampRate(m.curve.front().fnmr))});
    }
    for (const ErrorPoint& p : m.curve) {
        if (!std::isnan(prevFmr)) fmrLine.push_back({X(p.t), Y(prevFmr)});
        if (!std::isnan(prevFnmr)) fnmrLine.push_back({X(p.t), Y(prevFnmr)});
        fmrLine.push_back({X(p.t), Y(clampRate(p.fmr))});
        fnmrLine.push_back({X(p.t), Y(clampRate(p.fnmr))});
        prevFmr = clampRate(p.fmr), prevFnmr = clampRate(p.fnmr);
    }
    if (!m.curve.empty()) {
        fmrLine.push_back({X(hi), Y(prevFmr)});
        fnmrLine.push_back({X(hi), Y(prevFnmr)});
    }
    c.polyline(fmrLine, kImpostor, 2.0);         // FMR: 타인 비교에서 나온다 → 타인 색, 실선
    c.polyline(fnmrLine, kGenuine, 2.0, true);  // FNMR: 본인 비교에서 나온다 → 본인 색, 점선
    if (!std::isnan(m.eer.eer)) {
        const double t = m.eer.threshold();
        c.line(X(t), f.y0, X(t), f.y1, kGuide, 1, true);
        c.fillCircle(X(t), Y(m.eer.eer), 4.5, kInk, kWhite);
    }
    // 곡선 끝에 바로 이름: 오른쪽 끝에서 FNMR은 위(100 %), FMR은 아래(0 %)에 평평하게 붙어 있다
    if (!m.curve.empty()) {
        haloText(c, f.x1 - 6, Y(prevFnmr) + (prevFnmr > 0.5 ? 17 : -8), "FNMR(t)", kNoteSize, kInk, HAlign::Right);
        haloText(c, f.x1 - 6, Y(prevFmr) + (prevFmr > 0.5 ? 17 : -8), "FMR(t)", kNoteSize, kInk, HAlign::Right);
    }

    // 범례: 제목 아래, 그림 영역 밖
    double lx = f.x0;
    const double ly = f.y0 - 12;
    lx = legendLine(c, lx, ly, kImpostor, false, "FMR(t)");
    lx = legendLine(c, lx, ly, kGenuine, true, "FNMR(t)");
    c.fillCircle(lx + 6, ly - 4, 4.5, kInk, kWhite);
    c.text(lx + 16, ly, "EER " + percent(m.eer.eer) + " @ t = " + formatDouble(m.eer.threshold(), 4), kTickSize, kInk, HAlign::Left);
}

}  // namespace fpe

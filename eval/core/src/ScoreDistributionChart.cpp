#include "eval/ScoreDistributionChart.h"

#include <algorithm>
#include <cmath>

namespace fpe {

void ScoreDistributionChart::drawPlot(Canvas& c, const Frame& f) const {
    const Metrics& m = m_metrics;
    const int bins = std::max(10, m_style.histogramBins);
    double lo = 0, hi = 1;
    for (double s : m.genuineScores) lo = std::min(lo, s), hi = std::max(hi, s);
    for (double s : m.impostorScores) lo = std::min(lo, s), hi = std::max(hi, s);

    // 히스토그램 (각 집단 안에서의 비율)
    std::vector<double> genuine(bins, 0), impostor(bins, 0);
    auto binOf = [&](double s) { return std::clamp(static_cast<int>((s - lo) / (hi - lo) * bins), 0, bins - 1); };
    for (double s : m.genuineScores) genuine[binOf(s)] += 1.0 / m.genuineScores.size();
    for (double s : m.impostorScores) impostor[binOf(s)] += 1.0 / m.impostorScores.size();
    double top = 1e-9;
    for (int i = 0; i < bins; ++i) top = std::max({top, genuine[i], impostor[i]});

    // 세로축: 백분율 눈금을 1, 2, 5 단위로 맞추고, 가장 높은 막대 위에 여백을 둔다
    const double yStep = niceStep(100.0 * top, 5);
    const double yMax = std::ceil(100.0 * top * 1.05 / yStep) * yStep;
    const int yDecimals = decimalsFor(yStep);
    auto X = [&](double v) { return f.x0 + (v - lo) / (hi - lo) * (f.x1 - f.x0); };
    auto Y = [&](double fraction) { return f.y1 - 100.0 * fraction / yMax * (f.y1 - f.y0); };
    for (long long i = 0; i * yStep <= yMax + 1e-9; ++i) {
        const double v = i * yStep;
        if (i > 0) c.line(f.x0, Y(v / 100), f.x1, Y(v / 100), kGrid, 0.6);
        c.text(f.x0 - 7, Y(v / 100) + 4, tickLabel(v, yDecimals) + "%", kTickSize, kAxis, HAlign::Right);
    }
    // 가로축: 점수 범위에 맞는 눈금 (0 ~ 1이면 0.1 간격)
    const double xStep = niceStep(hi - lo, 10);
    const int xDecimals = decimalsFor(xStep);
    for (long long i = static_cast<long long>(std::ceil(lo / xStep - 1e-9)); i * xStep <= hi + 1e-9; ++i)
        c.text(X(i * xStep), f.y1 + 19, tickLabel(i * xStep, xDecimals), kTickSize, kAxis, HAlign::Center);

    // 막대: 두 분포가 겹치는 부분은 따로 칠한다 (투명도 없이도 보이게)
    for (int i = 0; i < bins; ++i) {
        const double x0 = X(lo + (hi - lo) * i / bins), x1 = X(lo + (hi - lo) * (i + 1) / bins);
        const double overlap = std::min(genuine[i], impostor[i]), larger = std::max(genuine[i], impostor[i]);
        if (larger > overlap) c.fillRect(x0, Y(larger), x1 - x0, Y(overlap) - Y(larger), genuine[i] > impostor[i] ? kGenuine : kImpostor);
        if (overlap > 0) c.fillRect(x0, Y(overlap), x1 - x0, f.y1 - Y(overlap), kOverlap);
    }

    // 범례: 제목 아래, 그림 영역 밖 (막대를 가리지 않게)
    double lx = f.x0;
    const double ly = f.y0 - 12;
    lx = legendSwatch(c, lx, ly, kGenuine, "Genuine (n=" + std::to_string(m.genuineScores.size()) + ")");
    lx = legendSwatch(c, lx, ly, kImpostor, "Impostor (n=" + std::to_string(m.impostorScores.size()) + ")");
    legendSwatch(c, lx, ly, kOverlap, "Overlap");
}

}  // namespace fpe

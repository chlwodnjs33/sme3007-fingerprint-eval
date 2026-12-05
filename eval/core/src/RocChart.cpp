#include "eval/RocChart.h"

#include <algorithm>
#include <cmath>

namespace fpe {

void RocChart::drawPlot(Canvas& c, const Frame& f) const {
    // 본인 수락률 GAR = 1 - FNMR 을 FMR(로그 눈금)에 대해 그린다
    const Metrics& m = m_metrics;
    const int ex0 = fmrAxisStart(m.nI);
    const LogScale X(ex0, f.x0, f.x1);
    auto Y = [&](double gar) { return f.y1 - std::clamp(gar, 0.0, 1.0) * (f.y1 - f.y0); };

    drawFmrAxis(c, X, ex0, f.y0, f.y1);
    for (int k = 1; k < 10; ++k) c.line(f.x0, Y(k / 10.0), f.x1, Y(k / 10.0), kGrid, 0.5);  // 모든 가로선을 같은 굵기로
    for (int k = 0; k <= 10; k += 2) c.text(f.x0 - 7, Y(k / 10.0) + 4, std::to_string(k * 10) + "%", kTickSize, kAxis, HAlign::Right);

    // FMR = 0인 점은 로그 축에 놓을 수 없으므로 그리지 않는다 (DET와 같은 이유)
    std::vector<Point> points;
    for (auto it = m.curve.rbegin(); it != m.curve.rend(); ++it)
        if (!std::isnan(it->fmr) && !std::isnan(it->fnmr) && X.visible(it->fmr)) points.push_back({X(it->fmr), Y(1.0 - it->fnmr)});
    c.polyline(points, kAccent, 2.0);

    const OperatingMark marks[] = {{1e-2, "FMR100", &m.fmr100}, {1e-3, "FMR1000", &m.fmr1000}};
    for (const OperatingMark& mark : marks) {
        if (std::log10(mark.fmr) < ex0 || !mark.point->defined()) continue;
        const double x = X(mark.fmr), y = Y(1.0 - mark.point->value);
        squareMarker(c, x, y, kAccent);
        // FMR100 글자는 표시의 오른쪽, FMR1000 글자는 왼쪽: 두 점의 GAR이 같아도 글자가 이어 붙지 않는다
        const std::string label = std::string("GAR ") + percent(1.0 - mark.point->value) + " @ FMR " + (mark.fmr == 1e-2 ? "1%" : "0.1%");
        if (mark.fmr == 1e-2) haloText(c, x + 7, y + 17, label, kNoteSize, kInk, HAlign::Left);
        else haloText(c, x - 7, y + 17, label, kNoteSize, kInk, HAlign::Right);
    }
}

}  // namespace fpe

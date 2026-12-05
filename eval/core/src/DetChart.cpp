#include "eval/DetChart.h"

#include <algorithm>
#include <cmath>

namespace fpe {

void DetChart::drawPlot(Canvas& c, const Frame& f) const {
    const Metrics& m = m_metrics;
    const int ex0 = fmrAxisStart(m.nI);
    const double nG = std::max<double>(1, double(m.nG));
    const int ey0 = std::max(-5, std::min(-2, static_cast<int>(std::floor(std::log10(1.0 / nG)))));
    const LogScale X(ex0, f.x0, f.x1), Y(ey0, f.y1, f.y0);

    // 눈금선 (보조 → 주)
    drawFmrAxis(c, X, ex0, f.y0, f.y1);
    for (int e = ey0; e < 0; ++e)
        for (int k = 2; k <= 9; ++k) c.line(f.x0, Y(k * decade(e)), f.x1, Y(k * decade(e)), kGrid, 0.5);
    for (int e = ey0; e <= 0; ++e) {
        c.line(f.x0, Y(decade(e)), f.x1, Y(decade(e)), kGridMajor, 0.8);
        c.text(f.x0 - 7, Y(decade(e)) + 4, decadeLabel(e), kTickSize, kAxis, HAlign::Right);
    }
    // EER 대각선 (FMR = FNMR)
    const double diagonalStart = decade(std::max(ex0, ey0));
    c.line(X(diagonalStart), Y(diagonalStart), X(1), Y(1), kGuide, 0.8, true);

    // 명세: FMR100 / FMR1000 / FMR10000 위치에 세로선
    const OperatingMark marks[] = {{1e-2, "FMR100", &m.fmr100}, {1e-3, "FMR1000", &m.fmr1000}, {1e-4, "FMR10000", &m.fmr10000}};
    for (const OperatingMark& mark : marks) {
        if (std::log10(mark.fmr) < ex0) continue;
        c.line(X(mark.fmr), f.y0, X(mark.fmr), f.y1, kAxis, 1.0);
        c.text(X(mark.fmr) - 5, f.y0 + 8, mark.name, kNoteSize, kAxis, HAlign::Right, false, true);
    }

    // 곡선: 임계값마다 (FMR, FNMR), FMR 순서로. FMR = 0이나 FNMR = 0인 점은 로그 눈금에 놓을 수 없으므로 그리지 않는다
    // (예전에는 축 끝에 붙여 그려 왼쪽 가장자리에 가짜 세로선이 생겼다). FMR = 0에서의 값은 ZeroFMR 표시로 따로 보여 준다.
    std::vector<Point> points;
    for (auto it = m.curve.rbegin(); it != m.curve.rend(); ++it)
        if (!std::isnan(it->fmr) && !std::isnan(it->fnmr) && X.visible(it->fmr) && Y.visible(it->fnmr))
            points.push_back({X(it->fmr), Y(it->fnmr)});
    c.polyline(points, kAccent, 2.0);

    // 타인 비교가 1만 회보다 적으면 FMR <= 0.01 %는 FMR = 0과 같다 → FMR10000 = ZeroFMR
    const bool fmr10000IsZeroFmr = m.nI < 10000;
    const bool eerShown = !std::isnan(m.eer.eer) && X.visible(m.eer.eer) && Y.visible(m.eer.eer);
    for (const OperatingMark& mark : marks) {
        if (std::log10(mark.fmr) < ex0 || !mark.point->defined() || !Y.visible(mark.point->value)) continue;
        if (mark.fmr == 1e-4 && fmr10000IsZeroFmr) continue;  // 아래의 ZeroFMR 표시와 같은 점
        const double x = X(mark.fmr), y = Y(mark.point->value);
        squareMarker(c, x, y, kAccent);
        // 글자는 오른쪽 위에 둔다. 그 자리에 EER 점이 있으면(두 점이 가까우면) 왼쪽 아래로 옮긴다
        const std::string label = std::string(mark.name) + " " + percent(mark.point->value);
        const double width = kNoteSize * 0.56 * static_cast<double>(label.size()) + 12;
        const bool collides = eerShown && X(m.eer.eer) > x - 4 && X(m.eer.eer) < x + width && std::fabs(Y(m.eer.eer) - y) < 2.2 * kNoteSize;
        if (collides) haloText(c, x - 7, y + 17, label, kNoteSize, kInk, HAlign::Right);
        else haloText(c, x + 7, y - 7, label, kNoteSize, kInk, HAlign::Left);
    }
    if (m.zeroFmr.defined() && Y.visible(m.zeroFmr.value)) {
        // FMR = 0인 점: 왼쪽 축에 속이 빈 표시
        const double y = Y(m.zeroFmr.value);
        c.fillCircle(f.x0, y, kMarker / 2, kWhite, kAccent);
        haloText(c, f.x0 + 7, y + 15, std::string(fmr10000IsZeroFmr ? "FMR10000 = ZeroFMR " : "ZeroFMR ") + percent(m.zeroFmr.value), kNoteSize,
                 kInk, HAlign::Left);
    }
    if (eerShown) {
        // EER 글자는 오른쪽 위: 곡선은 EER 점의 왼쪽 위와 오른쪽 아래로 지나가므로 이 자리가 비어 있다
        const double x = X(m.eer.eer), y = Y(m.eer.eer);
        squareMarker(c, x, y, kInk);
        haloText(c, x + 8, y - 9, "EER " + percent(m.eer.eer), kNoteSize, kInk, HAlign::Left, true);
    }
    if (fmr10000IsZeroFmr)  // 해상도 안내: 1/N_I보다 작은 FMR은 관측할 수 없다
        haloText(c, f.x1 - 6, f.y1 - 8, "FMR step 1/N_I = " + percent(1.0 / std::max<size_t>(1, m.nI)) + " (N_I = " + std::to_string(m.nI) + ")",
                 kNoteSize, kMuted, HAlign::Right);
}

}  // namespace fpe

#include "eval/Chart.h"

#include <algorithm>
#include <cmath>

#include "eval/EmfCanvas.h"
#include "eval/PdfCanvas.h"
#include "eval/SvgCanvas.h"

namespace fpe {

namespace {
// 그래프 색
const Rgb kBlack{0, 0, 0}, kAxis{60, 60, 60}, kGrid{225, 225, 225}, kGridMajor{200, 200, 200};
const Rgb kBlue{20, 70, 200}, kRed{220, 40, 40}, kGreen{30, 140, 50};
const Rgb kGenuineFill{102, 187, 106}, kImpostorFill{239, 108, 108}, kOverlapFill{170, 120, 80};

std::string percent(double v, int decimals = 2) { return std::isnan(v) ? "N/A" : formatDouble(100.0 * v, decimals) + "%"; }

std::string decadeLabel(int exponent) {
    if (exponent == 0) return "1";
    if (exponent == -1) return "0.1";
    return "1e" + std::to_string(exponent);
}

double decade(int exponent) { return std::pow(10.0, exponent); }

// FMR 축의 시작 지수: 가장 작은 0이 아닌 FMR(1/N_I)보다 한 자리 아래, 적어도 1e-4까지
int fmrAxisStart(size_t impostorTotal) {
    const double n = std::max<double>(1, double(impostorTotal));
    return std::max(-6, std::min(-4, static_cast<int>(std::floor(std::log10(1.0 / n))) - 1));
}

// [함수 객체: () 연산자 오버로딩] 비율 값을 로그 눈금의 화면 좌표로 바꾼다.
//   LogScale x(-4, frame.x0, frame.x1);   double px = x(0.01);
class LogScale {
public:
    LogScale(int minExponent, double from, double to) : m_min(minExponent), m_from(from), m_to(to) {}
    double operator()(double value) const {
        const double l = std::log10(std::max(value, std::pow(10.0, m_min)));
        return m_from + (l - m_min) / (0 - m_min) * (m_to - m_from);
    }

private:
    int m_min;
    double m_from, m_to;
};

// 운용점 표시용 (FMR 기준값, 이름, 지표)
struct OperatingMark {
    double fmr;
    const char* name;
    const OperatingPoint* point;
};
}  // namespace

// ================================================================== Chart (공통)
void Chart::draw(Canvas& c) const {
    const Frame f{70, 40, c.width() - 25, c.height() - 55};
    drawPlot(c, f);  // [동적 바인딩] 파생 클래스의 내용 그리기
    const std::string fullTitle = title() + (m_style.subtitle.empty() ? std::string() : " - " + m_style.subtitle);
    c.text(f.midX(), f.y0 - 12, fullTitle, 13, kBlack, HAlign::Center, true);
    c.strokeRect(f.x0, f.y0, f.x1 - f.x0, f.y1 - f.y0, kAxis, 1);
    c.text(f.midX(), c.height() - 18, xAxisLabel(), 11, kBlack, HAlign::Center);
    c.text(yAxisLabelX(), f.midY(), yAxisLabel(), 11, kBlack, HAlign::Center, false, true);
}

std::string Chart::toSvg(double width, double height) const {
    SvgCanvas canvas(width, height);
    draw(canvas);
    return canvas.document();
}

std::vector<uint8_t> Chart::toPdf(double width, double height) const {
    PdfCanvas canvas(width, height);
    draw(canvas);
    return canvas.document();
}

void Chart::saveEmf(const fs::path& file, double width, double height) const {
    EmfCanvas canvas(width, height, file);
    draw(canvas);
    canvas.finish();
}

std::unique_ptr<Chart> Chart::create(ChartKind kind, const Metrics& metrics, const ChartStyle& style) {
    switch (kind) {
        case ChartKind::Det: return std::make_unique<DetChart>(metrics, style);
        case ChartKind::ScoreDistribution: return std::make_unique<ScoreDistributionChart>(metrics, style);
        case ChartKind::ErrorRates: return std::make_unique<ErrorRateChart>(metrics, style);
        case ChartKind::Roc: return std::make_unique<RocChart>(metrics, style);
    }
    return nullptr;
}

// ================================================================== DET 곡선
void DetChart::drawPlot(Canvas& c, const Frame& f) const {
    const Metrics& m = m_metrics;
    const int ex0 = fmrAxisStart(m.nI);
    const double nG = std::max<double>(1, double(m.nG));
    const int ey0 = std::max(-5, std::min(-2, static_cast<int>(std::floor(std::log10(1.0 / nG)))));
    const LogScale X(ex0, f.x0, f.x1), Y(ey0, f.y1, f.y0);

    // 눈금선 (보조 → 주)
    for (int e = ex0; e < 0; ++e)
        for (int k = 2; k <= 9; ++k) c.line(X(k * decade(e)), f.y0, X(k * decade(e)), f.y1, kGrid, 0.5);
    for (int e = ey0; e < 0; ++e)
        for (int k = 2; k <= 9; ++k) c.line(f.x0, Y(k * decade(e)), f.x1, Y(k * decade(e)), kGrid, 0.5);
    for (int e = ex0; e <= 0; ++e) {
        c.line(X(decade(e)), f.y0, X(decade(e)), f.y1, kGridMajor, 0.8);
        c.text(X(decade(e)), f.y1 + 16, decadeLabel(e), 10, kAxis, HAlign::Center);
    }
    for (int e = ey0; e <= 0; ++e) {
        c.line(f.x0, Y(decade(e)), f.x1, Y(decade(e)), kGridMajor, 0.8);
        c.text(f.x0 - 6, Y(decade(e)) + 4, decadeLabel(e), 10, kAxis, HAlign::Right);
    }
    // EER 대각선 (FMR = FNMR)
    const double diagonalStart = decade(std::max(ex0, ey0));
    c.line(X(diagonalStart), Y(diagonalStart), X(1), Y(1), Rgb{120, 120, 120}, 0.8);

    // 명세: FMR100 / FMR1000 / FMR10000 위치에 세로선
    const OperatingMark marks[] = {{1e-2, "FMR100", &m.fmr100}, {1e-3, "FMR1000", &m.fmr1000}, {1e-4, "FMR10000", &m.fmr10000}};
    for (const OperatingMark& mark : marks) {
        if (std::log10(mark.fmr) < ex0) continue;
        c.line(X(mark.fmr), f.y0, X(mark.fmr), f.y1, Rgb{40, 40, 40}, 1.0);
        c.text(X(mark.fmr) - 4, f.y0 + 6, mark.name, 8.5, kAxis, HAlign::Right, false, true);
    }

    // 곡선: 임계값마다 (FMR, FNMR), FMR 순서로
    std::vector<Point> points;
    for (auto it = m.curve.rbegin(); it != m.curve.rend(); ++it)
        if (!std::isnan(it->fmr) && !std::isnan(it->fnmr)) points.push_back({X(it->fmr), Y(it->fnmr)});
    c.polyline(points, kBlue, 1.8);

    auto marker = [&](double x, double y) {
        c.fillRect(x - 3.5, y - 3.5, 7, 7, kBlue);
        c.strokeRect(x - 3.5, y - 3.5, 7, 7, kBlack, 0.8);
    };
    for (const OperatingMark& mark : marks) {
        if (std::log10(mark.fmr) < ex0 || !mark.point->defined()) continue;
        const double x = X(mark.fmr), y = Y(mark.point->value);
        marker(x, y);
        c.text(x + 6, y - 6, std::string(mark.name) + " " + percent(mark.point->value), 9, kBlack, HAlign::Left);
    }
    if (!std::isnan(m.eer.eer) && m.eer.eer > 0) {
        const double x = X(m.eer.eer), y = Y(m.eer.eer);
        marker(x, y);
        c.text(x + 6, y + 13, "EER " + percent(m.eer.eer), 9, kBlack, HAlign::Left);
    }
}

// ================================================================== 점수 분포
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
    top *= 1.08;  // 위쪽 여백

    auto X = [&](double v) { return f.x0 + (v - lo) / (hi - lo) * (f.x1 - f.x0); };
    auto Y = [&](double fraction) { return f.y1 - fraction / top * (f.y1 - f.y0); };
    for (int k = 1; k <= 4; ++k) c.line(f.x0, Y(top / 1.08 * k / 4), f.x1, Y(top / 1.08 * k / 4), kGrid, 0.6);
    for (int k = 0; k <= 10; ++k) {
        const double v = lo + (hi - lo) * k / 10.0;
        c.text(X(v), f.y1 + 16, formatDouble(v, 1), 10, kAxis, HAlign::Center);
    }
    for (int k = 0; k <= 4; ++k)
        c.text(f.x0 - 6, Y(top / 1.08 * k / 4) + 4, formatDouble(100.0 * top / 1.08 * k / 4, 1) + "%", 9.5, kAxis, HAlign::Right);

    // 막대: 두 분포가 겹치는 부분은 섞인 색으로 칠한다 (투명도 없이도 보이게)
    for (int i = 0; i < bins; ++i) {
        const double x0 = X(lo + (hi - lo) * i / bins), x1 = X(lo + (hi - lo) * (i + 1) / bins);
        const double overlap = std::min(genuine[i], impostor[i]), larger = std::max(genuine[i], impostor[i]);
        if (larger > overlap) c.fillRect(x0, Y(larger), x1 - x0, Y(overlap) - Y(larger), genuine[i] > impostor[i] ? kGenuineFill : kImpostorFill);
        if (overlap > 0) c.fillRect(x0, Y(overlap), x1 - x0, f.y1 - Y(overlap), kOverlapFill);
    }

    // 범례
    const double lx = f.x0 + 12, ly = f.y0 + 12;
    c.fillRect(lx, ly, 22, 10, kGenuineFill);
    c.text(lx + 28, ly + 9, "Genuine (n=" + std::to_string(m.genuineScores.size()) + ")", 10, kBlack, HAlign::Left);
    c.fillRect(lx, ly + 16, 22, 10, kImpostorFill);
    c.text(lx + 28, ly + 25, "Impostor (n=" + std::to_string(m.impostorScores.size()) + ")", 10, kBlack, HAlign::Left);
    c.fillRect(lx, ly + 32, 22, 10, kOverlapFill);
    c.text(lx + 28, ly + 41, "Overlap", 10, kBlack, HAlign::Left);
}

// ================================================================== ROC 곡선
void RocChart::drawPlot(Canvas& c, const Frame& f) const {
    // 본인 수락률 GAR = 1 - FNMR 을 FMR(로그 눈금)에 대해 그린다
    const Metrics& m = m_metrics;
    const int ex0 = fmrAxisStart(m.nI);
    const LogScale X(ex0, f.x0, f.x1);
    auto Y = [&](double gar) { return f.y1 - std::clamp(gar, 0.0, 1.0) * (f.y1 - f.y0); };

    for (int e = ex0; e < 0; ++e)
        for (int k = 2; k <= 9; ++k) c.line(X(k * decade(e)), f.y0, X(k * decade(e)), f.y1, kGrid, 0.5);
    for (int e = ex0; e <= 0; ++e) {
        c.line(X(decade(e)), f.y0, X(decade(e)), f.y1, kGridMajor, 0.8);
        c.text(X(decade(e)), f.y1 + 16, decadeLabel(e), 10, kAxis, HAlign::Center);
    }
    for (int k = 0; k <= 10; ++k) {
        c.line(f.x0, Y(k / 10.0), f.x1, Y(k / 10.0), k % 5 ? kGrid : kGridMajor, k % 5 ? 0.5 : 0.8);
        if (k % 2 == 0) c.text(f.x0 - 6, Y(k / 10.0) + 4, std::to_string(k * 10) + "%", 10, kAxis, HAlign::Right);
    }

    std::vector<Point> points;
    for (auto it = m.curve.rbegin(); it != m.curve.rend(); ++it)
        if (!std::isnan(it->fmr) && !std::isnan(it->fnmr)) points.push_back({X(it->fmr), Y(1.0 - it->fnmr)});
    c.polyline(points, kBlue, 1.8);

    const OperatingMark marks[] = {{1e-2, "FMR100", &m.fmr100}, {1e-3, "FMR1000", &m.fmr1000}};
    for (const OperatingMark& mark : marks) {
        if (std::log10(mark.fmr) < ex0 || !mark.point->defined()) continue;
        const double x = X(mark.fmr), y = Y(1.0 - mark.point->value);
        c.fillCircle(x, y, 3.5, kBlue, kBlack);
        c.text(x + 6, y + 14, std::string("GAR ") + percent(1.0 - mark.point->value) + " @ FMR " + (mark.fmr == 1e-2 ? "1%" : "0.1%"), 9,
               kBlack, HAlign::Left);
    }
}

// ================================================================== FMR(t), FNMR(t)
void ErrorRateChart::drawPlot(Canvas& c, const Frame& f) const {
    const Metrics& m = m_metrics;
    double lo = 0, hi = 1;
    for (const ErrorPoint& p : m.curve) lo = std::min(lo, p.t), hi = std::max(hi, std::min(p.t, 1.0e6));
    auto X = [&](double t) { return f.x0 + (std::clamp(t, lo, hi) - lo) / (hi - lo) * (f.x1 - f.x0); };
    auto Y = [&](double rate) { return f.y1 - rate * (f.y1 - f.y0); };
    auto clampRate = [](double v) { return std::clamp(v, 0.0, 1.0); };

    for (int k = 0; k <= 5; ++k) {
        c.line(f.x0, Y(k / 5.0), f.x1, Y(k / 5.0), kGrid, 0.6);
        c.text(f.x0 - 6, Y(k / 5.0) + 4, std::to_string(k * 20) + "%", 10, kAxis, HAlign::Right);
    }
    for (int k = 0; k <= 10; ++k)
        c.text(X(lo + (hi - lo) * k / 10.0), f.y1 + 16, formatDouble(lo + (hi - lo) * k / 10.0, 1), 10, kAxis, HAlign::Center);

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
    c.polyline(fmrLine, kRed, 1.8);
    c.polyline(fnmrLine, kGreen, 1.8);
    if (!std::isnan(m.eer.eer)) {
        const double t = m.eer.threshold();
        c.line(X(t), f.y0, X(t), f.y1, Rgb{110, 110, 110}, 1, true);
        c.fillCircle(X(t), Y(m.eer.eer), 4, kBlack, kBlack);
    }

    // 범례: 왼쪽 가운데 (쓸 만한 매처라면 이 부분은 FMR ~100%, FNMR ~0%라 곡선과 겹치지 않는다)
    const double lx = f.x0 + 18, ly = Y(0.45);
    c.fillRect(lx - 6, ly - 4, 175, 54, Rgb{255, 255, 255});
    c.strokeRect(lx - 6, ly - 4, 175, 54, kGridMajor, 0.8);
    c.line(lx, ly + 6, lx + 22, ly + 6, kRed, 1.8);
    c.text(lx + 28, ly + 10, "FMR(t)", 10, kBlack, HAlign::Left);
    c.line(lx, ly + 22, lx + 22, ly + 22, kGreen, 1.8);
    c.text(lx + 28, ly + 26, "FNMR(t)", 10, kBlack, HAlign::Left);
    c.fillCircle(lx + 11, ly + 38, 3.5, kBlack, kBlack);
    c.text(lx + 28, ly + 42, "EER=" + percent(m.eer.eer) + " @ t=" + formatDouble(m.eer.threshold(), 4), 10, kBlack, HAlign::Left);
}

}  // namespace fpe

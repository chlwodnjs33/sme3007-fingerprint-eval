#include "eval/Chart.h"

#include <algorithm>
#include <cmath>

#include "eval/DetChart.h"
#include "eval/EmfCanvas.h"
#include "eval/ErrorRateChart.h"
#include "eval/PdfCanvas.h"
#include "eval/RocChart.h"
#include "eval/ScoreDistributionChart.h"
#include "eval/SvgCanvas.h"

namespace fpe {

// ================================================================== 공통 그리기 순서
void Chart::draw(Canvas& c) const {
    const Frame f{80, topMargin(), c.width() - 24, c.height() - 62};
    drawPlot(c, f);  // [동적 바인딩] 파생 클래스의 내용 그리기
    const std::string fullTitle = title() + (m_style.subtitle.empty() ? std::string() : " - " + m_style.subtitle);
    c.text(c.width() / 2, 26, fullTitle, kTitleSize, kInk, HAlign::Center, true);
    c.strokeRect(f.x0, f.y0, f.x1 - f.x0, f.y1 - f.y0, kAxis, 1);
    c.text(f.midX(), c.height() - 16, xAxisLabel(), kAxisLabelSize, kInk, HAlign::Center);
    c.text(yAxisLabelX(), f.midY(), yAxisLabel(), kAxisLabelSize, kInk, HAlign::Center, false, true);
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

// ================================================================== 숫자·눈금 도구
std::string Chart::percent(double v, int decimals) { return std::isnan(v) ? "N/A" : formatDouble(100.0 * v, decimals) + "%"; }

std::string Chart::decadeLabel(int exponent) {
    if (exponent == 0) return "1";
    if (exponent == -1) return "0.1";
    if (exponent == -2) return "0.01";
    return "1e" + std::to_string(exponent);
}

double Chart::decade(int exponent) { return std::pow(10.0, exponent); }

// FMR 축의 시작 지수: 가장 작은 0이 아닌 FMR(1/N_I)보다 한 자리 아래, 적어도 1e-4까지
int Chart::fmrAxisStart(size_t impostorTotal) {
    const double n = std::max<double>(1, double(impostorTotal));
    return std::max(-6, std::min(-4, static_cast<int>(std::floor(std::log10(1.0 / n))) - 1));
}

// 보기 좋은 눈금 간격: 1, 2, 5 × 10^k 중 눈금이 maxTicks개 이하가 되는 가장 작은 값
double Chart::niceStep(double range, int maxTicks) {
    if (!(range > 0)) return 1;
    const double raw = range / maxTicks;
    const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
    const double r = raw / magnitude;
    return (r <= 1 ? 1 : r <= 2 ? 2 : r <= 5 ? 5 : 10) * magnitude;
}

// 간격에 맞는 소수 자리 수 (0.25 → 2, 5 → 0)
int Chart::decimalsFor(double step) {
    int decimals = 0;
    while (decimals < 6 && std::fabs(step * std::pow(10.0, decimals) - std::round(step * std::pow(10.0, decimals))) > 1e-9) ++decimals;
    return decimals;
}

// 눈금 글자: 정수 배로 계산한 값이라도 0 근처는 "-0.0"이 되지 않게 0으로
std::string Chart::tickLabel(double value, int decimals) { return formatDouble(std::fabs(value) < 1e-12 ? 0.0 : value, decimals); }

// ================================================================== 그리기 도구
// 글자 뒤에 흰 바탕을 깔아 곡선·눈금선 위에서도 읽히게 한다 (글자 폭은 글자 수로 어림한다: 그래프 글자는 영문·숫자)
void Chart::haloText(Canvas& c, double x, double y, const std::string& text, double size, Rgb color, HAlign align, bool bold) {
    const double width = size * 0.56 * static_cast<double>(text.size()) + 4;
    const double left = align == HAlign::Left ? x - 2 : align == HAlign::Center ? x - width / 2 : x - width + 2;
    c.fillRect(left, y - size * 0.85, width, size * 1.15, kWhite);
    c.text(x, y, text, size, color, align, bold);
}

void Chart::squareMarker(Canvas& c, double x, double y, Rgb fill) {
    c.fillRect(x - kMarker / 2, y - kMarker / 2, kMarker, kMarker, fill);
    c.strokeRect(x - kMarker / 2, y - kMarker / 2, kMarker, kMarker, kWhite, 1.2);  // 곡선과 겹쳐도 테두리로 구분
}

// 로그 FMR 축의 보조·주 눈금선과 눈금 글자
void Chart::drawFmrAxis(Canvas& c, const LogScale& X, int ex0, double y0, double y1) {
    for (int e = ex0; e < 0; ++e)
        for (int k = 2; k <= 9; ++k) c.line(X(k * decade(e)), y0, X(k * decade(e)), y1, kGrid, 0.5);
    for (int e = ex0; e <= 0; ++e) {
        c.line(X(decade(e)), y0, X(decade(e)), y1, kGridMajor, 0.8);
        c.text(X(decade(e)), y1 + 19, decadeLabel(e), kTickSize, kAxis, HAlign::Center);
    }
}

// 범례 한 칸: 선(실선/점선) 또는 네모 + 이름. 다음 칸의 x를 돌려준다.
double Chart::legendLine(Canvas& c, double x, double y, Rgb color, bool dashed, const std::string& label) {
    if (dashed) {
        c.polyline({{x, y - 4}, {x + 26, y - 4}}, color, 2.2, true);
    } else {
        c.line(x, y - 4, x + 26, y - 4, color, 2.2);
    }
    c.text(x + 32, y, label, kTickSize, kInk, HAlign::Left);
    return x + 32 + kTickSize * 0.56 * static_cast<double>(label.size()) + 22;
}

double Chart::legendSwatch(Canvas& c, double x, double y, Rgb color, const std::string& label) {
    c.fillRect(x, y - 10, 14, 10, color);
    c.text(x + 20, y, label, kTickSize, kInk, HAlign::Left);
    return x + 20 + kTickSize * 0.56 * static_cast<double>(label.size()) + 22;
}

}  // namespace fpe

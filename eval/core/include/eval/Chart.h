// 리포트 그래프의 추상 기반 클래스 (명세의 출력 그래프 + ROC).
//
// [상속 + 가상 함수] 모든 그래프는 "그림 영역 → 제목·테두리 → 축 이름" 순서로 그린다.
// 이 공통 순서는 기반 클래스 Chart::draw()에 한 번만 쓰고, 그래프마다 다른 부분(내용, 제목, 축 이름)은
// 파생 클래스가 가상 함수를 재정의해서 채운다.
// [protected 멤버] 파생 그래프들이 함께 쓰는 색·글자 크기·그리기 도구는 기반 클래스의 protected static 멤버로 둔다.
//
//   Chart (추상)
//     ├ DetChart                DET 곡선 (FMR100 / FMR1000 / FMR10000 표시)      DetChart.h
//     ├ ScoreDistributionChart  본인/타인 점수 분포                               ScoreDistributionChart.h
//     ├ ErrorRateChart          임계값에 따른 FMR(t), FNMR(t)                     ErrorRateChart.h
//     └ RocChart                ROC 곡선                                          RocChart.h
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "eval/Canvas.h"
#include "eval/LogScale.h"
#include "eval/Metrics.h"
#include "eval/Util.h"

namespace fpe {

enum class ChartKind { Det, ScoreDistribution, ErrorRates, Roc };

struct ChartStyle {
    std::string subtitle;  // 제목 뒤에 붙일 DB 이름
    int histogramBins = 100;
};

class Chart {
public:
    Chart(const Metrics& metrics, const ChartStyle& style) : m_metrics(metrics), m_style(style) {}
    virtual ~Chart() = default;

    void draw(Canvas& canvas) const;  // 공통 그리기 순서

    // 파일 형식별 출력 (같은 draw()를 서로 다른 Canvas에 그린다)
    std::string toSvg(double width = 640, double height = 480) const;
    std::vector<uint8_t> toPdf(double width = 640, double height = 480) const;
    void saveEmf(const fs::path& file, double width = 640, double height = 480) const;

    virtual const char* fileStem() const = 0;  // 저장 파일 이름 ("det_curve" ...)

    static std::unique_ptr<Chart> create(ChartKind kind, const Metrics& metrics, const ChartStyle& style);  // [static 팩토리 함수]

protected:
    // 그림 영역 (캔버스 좌표, y0이 위쪽)
    struct Frame {
        double x0, y0, x1, y1;
        double midX() const { return (x0 + x1) / 2; }
        double midY() const { return (y0 + y1) / 2; }
    };

    // 운용점 표시용 (FMR 기준값, 이름, 지표)
    struct OperatingMark {
        double fmr;
        const char* name;
        const OperatingPoint* point;
    };

    virtual void drawPlot(Canvas& canvas, const Frame& frame) const = 0;  // 그래프 내용
    virtual std::string title() const = 0;
    virtual std::string xAxisLabel() const = 0;
    virtual std::string yAxisLabel() const = 0;
    virtual double yAxisLabelX() const { return 20; }  // 세로축 이름의 x 위치
    virtual double topMargin() const { return 44; }    // 그림 영역 위 여백 (범례를 제목 아래에 두는 그래프는 더 넓다)

    // ---- 그래프 색. GUI(Theme.cpp)와 같은 값을 쓴다.
    // 본인/타인은 파랑/주황: 색각 이상(적록)에서도 구분된다 (OKLab ΔE 22.8, 빨강/초록은 3.1).
    // 같은 이유로 FNMR(본인 기반)은 점선, FMR(타인 기반)은 실선으로 그려 흑백 인쇄에서도 구분된다.
    static constexpr Rgb kInk{29, 35, 48}, kAxis{70, 76, 88}, kMuted{93, 102, 117};
    static constexpr Rgb kGrid{230, 233, 238}, kGridMajor{200, 205, 214}, kGuide{150, 156, 166}, kWhite{255, 255, 255};
    static constexpr Rgb kAccent{31, 79, 168};                           // 곡선이 하나인 그래프 (DET, ROC)
    static constexpr Rgb kGenuine{42, 127, 193}, kImpostor{217, 95, 2};  // 본인, 타인
    static constexpr Rgb kOverlap{130, 111, 98};                         // 두 분포가 겹치는 부분 (두 색의 중간)

    // ---- 글자 크기: 640 × 480 그림을 Word에서 14 cm 폭으로 넣었을 때 눈금이 약 7.5pt
    static constexpr double kTitleSize = 15, kAxisLabelSize = 13, kTickSize = 12, kNoteSize = 11;
    static constexpr double kMarker = 8;  // 운용점 표시 네모 크기

    // ---- 숫자·눈금 도구
    static std::string percent(double v, int decimals = 2);
    static std::string decadeLabel(int exponent);  // 10^e 눈금 글자 ("1", "0.1", "0.01", "1e-3")
    static double decade(int exponent);
    static int fmrAxisStart(size_t impostorTotal);  // FMR 축의 시작 지수
    static double niceStep(double range, int maxTicks);
    static int decimalsFor(double step);
    static std::string tickLabel(double value, int decimals);

    // ---- 그리기 도구
    static void haloText(Canvas& c, double x, double y, const std::string& text, double size, Rgb color, HAlign align, bool bold = false);
    static void squareMarker(Canvas& c, double x, double y, Rgb fill);
    static void drawFmrAxis(Canvas& c, const LogScale& X, int ex0, double y0, double y1);
    static double legendLine(Canvas& c, double x, double y, Rgb color, bool dashed, const std::string& label);
    static double legendSwatch(Canvas& c, double x, double y, Rgb color, const std::string& label);

    const Metrics& m_metrics;
    ChartStyle m_style;
};

}  // namespace fpe

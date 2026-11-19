// 리포트 그래프 4종 (명세의 출력 그래프 + ROC).
//
// [상속 + 가상 함수] 모든 그래프는 "그림 영역 → 제목·테두리 → 축 이름" 순서로 그린다.
// 이 공통 순서는 기반 클래스 Chart::draw()에 한 번만 쓰고, 그래프마다 다른 부분(내용, 제목, 축 이름)은
// 파생 클래스가 가상 함수를 재정의해서 채운다.
//
//   Chart (추상)
//     ├ DetChart                DET 곡선 (FMR100 / FMR1000 / FMR10000 표시)
//     ├ ScoreDistributionChart  본인/타인 점수 분포
//     ├ ErrorRateChart          임계값에 따른 FMR(t), FNMR(t)
//     └ RocChart                ROC 곡선
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "eval/Canvas.h"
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

    static std::unique_ptr<Chart> create(ChartKind kind, const Metrics& metrics, const ChartStyle& style);

protected:
    // 그림 영역 (캔버스 좌표, y0이 위쪽)
    struct Frame {
        double x0, y0, x1, y1;
        double midX() const { return (x0 + x1) / 2; }
        double midY() const { return (y0 + y1) / 2; }
    };

    virtual void drawPlot(Canvas& canvas, const Frame& frame) const = 0;  // 그래프 내용
    virtual std::string title() const = 0;
    virtual std::string xAxisLabel() const = 0;
    virtual std::string yAxisLabel() const = 0;
    virtual double yAxisLabelX() const { return 22; }  // 세로축 이름의 x 위치

    const Metrics& m_metrics;
    ChartStyle m_style;
};

class DetChart final : public Chart {
public:
    using Chart::Chart;  // 기반 클래스 생성자를 그대로 쓴다
    const char* fileStem() const override { return "det_curve"; }

protected:
    void drawPlot(Canvas& canvas, const Frame& frame) const override;
    std::string title() const override { return "DET Curve"; }
    std::string xAxisLabel() const override { return "FMR (False Match Rate)"; }
    std::string yAxisLabel() const override { return "FNMR (False Non-Match Rate)"; }
};

class ScoreDistributionChart final : public Chart {
public:
    using Chart::Chart;
    const char* fileStem() const override { return "score_distribution"; }

protected:
    void drawPlot(Canvas& canvas, const Frame& frame) const override;
    std::string title() const override { return "Score Distribution"; }
    std::string xAxisLabel() const override { return "Similarity score"; }
    std::string yAxisLabel() const override { return "Relative frequency (per class)"; }
    double yAxisLabelX() const override { return 20; }
};

class ErrorRateChart final : public Chart {
public:
    using Chart::Chart;
    const char* fileStem() const override { return "fmr_fnmr"; }

protected:
    void drawPlot(Canvas& canvas, const Frame& frame) const override;
    std::string title() const override { return "FMR(t) and FNMR(t)"; }
    std::string xAxisLabel() const override { return "Threshold t"; }
    std::string yAxisLabel() const override { return "Error rate"; }
};

class RocChart final : public Chart {
public:
    using Chart::Chart;
    const char* fileStem() const override { return "roc_curve"; }

protected:
    void drawPlot(Canvas& canvas, const Frame& frame) const override;
    std::string title() const override { return "ROC Curve"; }
    std::string xAxisLabel() const override { return "FMR (False Match Rate)"; }
    std::string yAxisLabel() const override { return "GAR = 1 - FNMR"; }
};

}  // namespace fpe

// 임계값 t에 따른 FMR(t), FNMR(t) 계단 곡선과 EER 위치.
#pragma once
#include "eval/Chart.h"

namespace fpe {

class ErrorRateChart final : public Chart {
public:
    using Chart::Chart;
    const char* fileStem() const override { return "fmr_fnmr"; }

protected:
    void drawPlot(Canvas& canvas, const Frame& frame) const override;
    std::string title() const override { return "FMR(t) and FNMR(t)"; }
    std::string xAxisLabel() const override { return "Threshold t"; }
    std::string yAxisLabel() const override { return "Error rate"; }
    double topMargin() const override { return 66; }
};

}  // namespace fpe

// DET 곡선: FMR(로그 눈금)에 대한 FNMR(로그 눈금). FMR100 / FMR1000 / FMR10000, ZeroFMR, EER 표시.
#pragma once
#include "eval/Chart.h"

namespace fpe {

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

}  // namespace fpe

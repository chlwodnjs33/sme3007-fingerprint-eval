// ROC 곡선: FMR(로그 눈금)에 대한 본인 수락률 GAR = 1 - FNMR.
#pragma once
#include "eval/Chart.h"

namespace fpe {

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

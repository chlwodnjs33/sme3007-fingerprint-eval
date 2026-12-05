// 점수 분포: 본인/타인 비교 점수의 히스토그램 (각 집단 안에서의 비율). 겹치는 부분은 따로 칠한다.
#pragma once
#include "eval/Chart.h"

namespace fpe {

class ScoreDistributionChart final : public Chart {
public:
    using Chart::Chart;
    const char* fileStem() const override { return "score_distribution"; }

protected:
    void drawPlot(Canvas& canvas, const Frame& frame) const override;
    std::string title() const override { return "Score Distribution"; }
    std::string xAxisLabel() const override { return "Similarity score"; }
    std::string yAxisLabel() const override { return "Relative frequency (per class)"; }
    double topMargin() const override { return 66; }
};

}  // namespace fpe

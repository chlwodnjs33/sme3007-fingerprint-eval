// 등록 규칙: 모든 영상을 등록한다.
#pragma once
#include "eval/EnrollRule.h"

namespace fpe {

class EnrollAll final : public EnrollRule {
public:
    std::vector<int> select(const Database&, const std::vector<int>& impressions, Rng&) const override { return impressions; }
};

}  // namespace fpe

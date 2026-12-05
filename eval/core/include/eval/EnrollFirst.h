// 등록 규칙: 손가락마다 첫 영상만 등록한다.
#pragma once
#include "eval/EnrollRule.h"

namespace fpe {

class EnrollFirst final : public EnrollRule {
public:
    std::vector<int> select(const Database&, const std::vector<int>& impressions, Rng&) const override {
        if (impressions.empty()) return {};
        return {impressions.front()};
    }
};

}  // namespace fpe

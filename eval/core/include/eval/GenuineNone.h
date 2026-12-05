// 본인 비교 규칙: 본인 비교를 하지 않는다.
#pragma once
#include "eval/GenuineRule.h"

namespace fpe {

class GenuineNone final : public GenuineRule {
public:
    std::vector<int> select(int, std::vector<int>, const std::vector<char>&, Rng&) const override { return {}; }
};

}  // namespace fpe

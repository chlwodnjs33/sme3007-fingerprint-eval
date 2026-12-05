// 본인 비교 규칙: 같은 손가락의 모든 순서쌍. (a,b)와 (b,a)를 모두 비교한다.
#pragma once
#include "eval/GenuineRule.h"

namespace fpe {

class GenuineAllOrdered final : public GenuineRule {
public:
    std::vector<int> select(int, std::vector<int> candidates, const std::vector<char>&, Rng&) const override { return candidates; }
};

}  // namespace fpe

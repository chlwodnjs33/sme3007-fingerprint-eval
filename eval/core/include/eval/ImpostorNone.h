// 타인 비교 규칙: 타인 비교를 하지 않는다.
#pragma once
#include "eval/ImpostorRule.h"

namespace fpe {

class ImpostorNone final : public ImpostorRule {
public:
    std::vector<int> select(const Database&, int, Rng&) const override { return {}; }
};

}  // namespace fpe

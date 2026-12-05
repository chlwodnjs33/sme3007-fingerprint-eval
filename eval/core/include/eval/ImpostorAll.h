// 타인 비교 규칙: 다른 손가락의 모든 영상과 비교한다.
#pragma once
#include "eval/ImpostorRule.h"

namespace fpe {

class ImpostorAll final : public ImpostorRule {
public:
    std::vector<int> select(const Database& db, int enrolled, Rng&) const override { return otherSubjects(db, enrolled); }
};

}  // namespace fpe

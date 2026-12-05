// 본인 비교 규칙 (명세의 "본인비교 조합 결정 규칙"): 등록 영상 하나와 비교할 같은 손가락의 영상을 고른다.
// candidates: 같은 손가락의 다른 영상들, isEnrolled: 영상별 등록 여부
//
// [상속 + 가상 함수] EnrollRule.h 와 같은 구조.
//
//   GenuineRule (추상) ─ GenuineNone, GenuineAllOrdered, GenuineAllUnordered, GenuineRandom
#pragma once
#include <memory>
#include <vector>

#include "eval/Plan.h"
#include "eval/Rng.h"

namespace fpe {

class GenuineRule {
public:
    virtual ~GenuineRule() = default;
    virtual std::vector<int> select(int enrolled, std::vector<int> candidates, const std::vector<char>& isEnrolled,
                                    Rng& rng) const = 0;
    static std::unique_ptr<GenuineRule> create(const PlanRules& rules);  // [static 팩토리 함수]
};

}  // namespace fpe

// 본인 비교 규칙: 같은 쌍은 한 번만 비교한다 (i < j).
#pragma once
#include <algorithm>

#include "eval/GenuineRule.h"

namespace fpe {

class GenuineAllUnordered final : public GenuineRule {
public:
    std::vector<int> select(int enrolled, std::vector<int> candidates, const std::vector<char>& isEnrolled, Rng&) const override {
        // 상대도 등록 영상이고 번호가 더 작으면, 그 쪽에서 이미 이 쌍을 비교했으므로 뺀다
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                        [&](int p) { return isEnrolled[p] && p < enrolled; }),
                         candidates.end());
        return candidates;
    }
};

}  // namespace fpe

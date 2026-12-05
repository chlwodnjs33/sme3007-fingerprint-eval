// 본인 비교 규칙: 등록 영상마다 같은 손가락의 영상 중 무작위 k개.
#pragma once
#include "eval/GenuineRule.h"

namespace fpe {

class GenuineRandom final : public GenuineRule {
public:
    explicit GenuineRandom(int k) : m_k(k) {}

    std::vector<int> select(int, std::vector<int> candidates, const std::vector<char>&, Rng& rng) const override {
        rng.keepRandom(candidates, m_k);
        return candidates;
    }

private:
    int m_k;
};

}  // namespace fpe

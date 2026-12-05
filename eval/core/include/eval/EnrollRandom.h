// 등록 규칙: 손가락마다 무작위로 k장을 등록한다 (시험 규칙의 시드로 재현된다).
#pragma once
#include "eval/EnrollRule.h"

namespace fpe {

class EnrollRandom final : public EnrollRule {
public:
    explicit EnrollRandom(int k) : m_k(k) {}

    std::vector<int> select(const Database&, const std::vector<int>& impressions, Rng& rng) const override {
        std::vector<int> picked = impressions;
        rng.keepRandom(picked, m_k);
        return picked;
    }

private:
    int m_k;
};

}  // namespace fpe

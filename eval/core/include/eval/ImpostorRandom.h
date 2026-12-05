// 타인 비교 규칙: 등록 영상마다 다른 손가락 영상 중 무작위 k개.
#pragma once
#include "eval/ImpostorRule.h"

namespace fpe {

class ImpostorRandom final : public ImpostorRule {
public:
    explicit ImpostorRandom(int k) : m_k(k) {}

    std::vector<int> select(const Database& db, int enrolled, Rng& rng) const override {
        std::vector<int> chosen = otherSubjects(db, enrolled);
        rng.keepRandom(chosen, m_k);
        return chosen;
    }

private:
    int m_k;
};

}  // namespace fpe

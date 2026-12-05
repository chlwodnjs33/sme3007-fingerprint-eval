// 등록 규칙: 지정한 순번의 영상들만 등록한다 (예: 1, 2번).
#pragma once
#include <algorithm>

#include "eval/EnrollRule.h"

namespace fpe {

class EnrollSelected final : public EnrollRule {
public:
    explicit EnrollSelected(std::vector<int> indices) : m_indices(std::move(indices)) {}

    std::vector<int> select(const Database& db, const std::vector<int>& impressions, Rng&) const override {
        std::vector<int> picked;
        for (int s : impressions)
            if (std::find(m_indices.begin(), m_indices.end(), db.sample(s).index) != m_indices.end()) picked.push_back(s);
        return picked;
    }

private:
    std::vector<int> m_indices;
};

}  // namespace fpe

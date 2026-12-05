// 타인 비교 규칙: 지정 순번의 영상끼리만 비교한다 (순번 0 = 각 손가락의 첫 영상, FVC 방식).
// 등록 영상 자신도 그 순번이어야 한다.
#pragma once
#include <string>

#include "eval/ImpostorRule.h"

namespace fpe {

class ImpostorSelectedImpression final : public ImpostorRule {
public:
    explicit ImpostorSelectedImpression(int index) : m_index(index) {}

    std::vector<int> select(const Database& db, int enrolled, Rng&) const override {
        const std::string& mySubject = db.sample(enrolled).subject;
        if (pick(db, mySubject) != enrolled) return {};  // 등록 영상이 지정 순번이 아니면 타인 비교 없음
        std::vector<int> chosen;
        for (const std::string& subject : db.subjects())
            if (subject != mySubject)
                if (int p = pick(db, subject); p >= 0) chosen.push_back(p);
        return chosen;
    }

private:
    // 그 손가락에서 해당 순번 영상 (없으면 -1)
    int pick(const Database& db, const std::string& subject) const {
        for (int s : db.samplesOf(subject))
            if (m_index <= 0 || db.sample(s).index == m_index) return s;
        return -1;
    }

    int m_index;
};

}  // namespace fpe

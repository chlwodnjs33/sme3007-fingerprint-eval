#include "eval/PlanGenerator.h"

#include <algorithm>

namespace fpe {

PlanGenerator::PlanGenerator(const Database& db, const PlanRules& rules)
    : m_db(db),
      m_rules(rules),
      m_rng(rules.seed),
      m_enrollRule(EnrollRule::create(rules)),
      m_genuineRule(GenuineRule::create(rules)),
      m_impostorRule(ImpostorRule::create(rules)) {}

Plan PlanGenerator::generate() {
    // 같은 객체로 다시 불러도 처음과 같은 계획이 나오도록, 이전 호출이 남긴 상태를 처음으로 되돌린다
    m_rng = Rng(m_rules.seed);
    m_added.clear();
    m_plan = Plan{};
    m_plan.seed = m_rules.seed;
    m_plan.rulesText = m_rules.describe();
    m_plan.source = "generated";

    selectEnrollments();
    addGenuineComparisons();
    addImpostorComparisons();

    if (m_rules.shuffleOrder) m_rng.shuffle(m_plan.comparisons);
    m_plan.collectTemplates(m_db.samples().size(), m_rules.shuffleOrder, m_rng);
    return m_plan;
}

void PlanGenerator::selectEnrollments() {
    m_enrolled.clear();
    m_isEnrolled.assign(m_db.samples().size(), 0);
    for (const std::string& subject : m_db.subjects()) {
        for (int s : m_enrollRule->select(m_db, m_db.samplesOf(subject), m_rng)) {
            m_enrolled.push_back(s);
            m_isEnrolled[s] = 1;
        }
    }
}

void PlanGenerator::addGenuineComparisons() {
    for (int e : m_enrolled) {
        std::vector<int> candidates;  // 같은 손가락의 다른 영상
        for (int p : m_db.samplesOf(m_db.sample(e).subject))
            if (p != e) candidates.push_back(p);
        for (int p : m_genuineRule->select(e, candidates, m_isEnrolled, m_rng)) addComparison(e, p, true);
    }
}

void PlanGenerator::addImpostorComparisons() {
    for (int e : m_enrolled) {
        std::vector<int> chosen = m_impostorRule->select(m_db, e, m_rng);
        if (m_rules.impostorSymmetric)  // (b,a)를 이미 했으면 (a,b)는 생략
            chosen.erase(std::remove_if(chosen.begin(), chosen.end(), [&](int p) { return m_isEnrolled[p] && p < e; }),
                         chosen.end());
        for (int p : chosen) addComparison(e, p, false);
    }
}

void PlanGenerator::addComparison(int enroll, int probe, bool genuine) {
    if (enroll == probe) return;  // 영상을 자기 자신과 비교하지 않는다
    if (m_db.sameContent(enroll, probe)) {  // 이름만 다른 같은 영상과도 비교하지 않는다
        ++m_plan.excludedIdentical;
        return;
    }
    if (!m_added.insert({enroll, probe}).second) return;  // 이미 넣은 쌍
    m_plan.comparisons.push_back({enroll, probe, genuine});
}

}  // namespace fpe

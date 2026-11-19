#include "eval/SelectionRules.h"

#include <algorithm>

namespace fpe {

// ================================================================== 등록 규칙
std::unique_ptr<EnrollRule> EnrollRule::create(const PlanRules& r) {
    switch (r.enroll) {
        case PlanRules::Enroll::All: return std::make_unique<EnrollAll>();
        case PlanRules::Enroll::FirstPerSubject: return std::make_unique<EnrollFirst>();
        case PlanRules::Enroll::Indices: return std::make_unique<EnrollSelected>(r.enrollIndices);
        case PlanRules::Enroll::RandomPerSubject: return std::make_unique<EnrollRandom>(r.enrollRandomK);
    }
    return std::make_unique<EnrollAll>();
}

std::vector<int> EnrollAll::select(const Database&, const std::vector<int>& impressions, Rng&) const { return impressions; }

std::vector<int> EnrollFirst::select(const Database&, const std::vector<int>& impressions, Rng&) const {
    if (impressions.empty()) return {};
    return {impressions.front()};
}

std::vector<int> EnrollSelected::select(const Database& db, const std::vector<int>& impressions, Rng&) const {
    std::vector<int> picked;
    for (int s : impressions)
        if (std::find(m_indices.begin(), m_indices.end(), db.sample(s).index) != m_indices.end()) picked.push_back(s);
    return picked;
}

std::vector<int> EnrollRandom::select(const Database&, const std::vector<int>& impressions, Rng& rng) const {
    std::vector<int> picked = impressions;
    rng.keepRandom(picked, m_k);
    return picked;
}

// ================================================================== 본인 비교 규칙
std::unique_ptr<GenuineRule> GenuineRule::create(const PlanRules& r) {
    switch (r.genuine) {
        case PlanRules::Genuine::None: return std::make_unique<GenuineNone>();
        case PlanRules::Genuine::AllOrdered: return std::make_unique<GenuineAllOrdered>();
        case PlanRules::Genuine::AllUnordered: return std::make_unique<GenuineAllUnordered>();
        case PlanRules::Genuine::RandomPerEnroll: return std::make_unique<GenuineRandom>(r.genuineRandomK);
    }
    return std::make_unique<GenuineNone>();
}

std::vector<int> GenuineAllOrdered::select(int, std::vector<int> candidates, const std::vector<char>&, Rng&) const {
    return candidates;
}

std::vector<int> GenuineAllUnordered::select(int enrolled, std::vector<int> candidates, const std::vector<char>& isEnrolled,
                                             Rng&) const {
    // 상대도 등록 영상이고 번호가 더 작으면, 그 쪽에서 이미 이 쌍을 비교했으므로 뺀다
    candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                    [&](int p) { return isEnrolled[p] && p < enrolled; }),
                     candidates.end());
    return candidates;
}

std::vector<int> GenuineRandom::select(int, std::vector<int> candidates, const std::vector<char>&, Rng& rng) const {
    rng.keepRandom(candidates, m_k);
    return candidates;
}

// ================================================================== 타인 비교 규칙
std::unique_ptr<ImpostorRule> ImpostorRule::create(const PlanRules& r) {
    switch (r.impostor) {
        case PlanRules::Impostor::None: return std::make_unique<ImpostorNone>();
        case PlanRules::Impostor::All: return std::make_unique<ImpostorAll>();
        case PlanRules::Impostor::FirstSample: return std::make_unique<ImpostorSelectedImpression>(0);
        case PlanRules::Impostor::SelectedIndex: return std::make_unique<ImpostorSelectedImpression>(r.impostorIndex);
        case PlanRules::Impostor::RandomPerEnroll: return std::make_unique<ImpostorRandom>(r.impostorRandomK);
    }
    return std::make_unique<ImpostorNone>();
}

std::vector<int> ImpostorRule::otherSubjects(const Database& db, int enrolled) {
    std::vector<int> others;
    const std::string& subject = db.sample(enrolled).subject;
    for (size_t p = 0; p < db.samples().size(); ++p)
        if (db.samples()[p].subject != subject) others.push_back(static_cast<int>(p));
    return others;
}

std::vector<int> ImpostorAll::select(const Database& db, int enrolled, Rng&) const { return otherSubjects(db, enrolled); }

int ImpostorSelectedImpression::pick(const Database& db, const std::string& subject) const {
    for (int s : db.samplesOf(subject))
        if (m_index <= 0 || db.sample(s).index == m_index) return s;
    return -1;
}

std::vector<int> ImpostorSelectedImpression::select(const Database& db, int enrolled, Rng&) const {
    const std::string& mySubject = db.sample(enrolled).subject;
    if (pick(db, mySubject) != enrolled) return {};  // 등록 영상이 지정 순번이 아니면 타인 비교 없음
    std::vector<int> chosen;
    for (const std::string& subject : db.subjects())
        if (subject != mySubject)
            if (int p = pick(db, subject); p >= 0) chosen.push_back(p);
    return chosen;
}

std::vector<int> ImpostorRandom::select(const Database& db, int enrolled, Rng& rng) const {
    std::vector<int> chosen = otherSubjects(db, enrolled);
    rng.keepRandom(chosen, m_k);
    return chosen;
}

}  // namespace fpe

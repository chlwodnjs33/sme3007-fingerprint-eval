#include "eval/Plan.h"

#include <algorithm>
#include <sstream>

namespace fpe {

// ------------------------------------------------------------------ Plan
size_t Plan::genuineCount() const {
    return static_cast<size_t>(std::count_if(comparisons.begin(), comparisons.end(), [](const Comparison& c) { return c.genuine; }));
}

size_t Plan::impostorCount() const { return comparisons.size() - genuineCount(); }

void Plan::collectTemplates(size_t sampleCount, bool shuffle, Rng& rng) {
    std::vector<char> needEnroll(sampleCount, 0), needProbe(sampleCount, 0);
    for (const Comparison& c : comparisons) needEnroll[c.enroll] = 1, needProbe[c.probe] = 1;
    enrollSamples.clear();
    probeSamples.clear();
    for (size_t i = 0; i < sampleCount; ++i) {
        if (needEnroll[i]) enrollSamples.push_back(static_cast<int>(i));
        if (needProbe[i]) probeSamples.push_back(static_cast<int>(i));
    }
    if (shuffle) {
        rng.shuffle(enrollSamples);
        rng.shuffle(probeSamples);
    }
}

Plan Plan::slice(size_t first, size_t last, size_t sampleCount) const {
    Plan part = *this;
    first = std::max<size_t>(1, first);
    last = std::min(last, comparisons.size());
    part.comparisons.clear();
    if (first <= last) part.comparisons.assign(comparisons.begin() + (first - 1), comparisons.begin() + last);

    // 원래의 템플릿 추출 순서는 유지하고, 남은 비교에 필요한 템플릿만 남긴다
    std::vector<char> needEnroll(sampleCount, 0), needProbe(sampleCount, 0);
    for (const Comparison& c : part.comparisons) needEnroll[c.enroll] = 1, needProbe[c.probe] = 1;
    part.enrollSamples.clear();
    part.probeSamples.clear();
    for (int s : enrollSamples)
        if (needEnroll[s]) part.enrollSamples.push_back(s);
    for (int s : probeSamples)
        if (needProbe[s]) part.probeSamples.push_back(s);
    part.rulesText = rulesText + "; partial " + std::to_string(first) + "-" + std::to_string(last) + " of " +
                     std::to_string(comparisons.size());
    return part;
}

// ------------------------------------------------------------------ PlanRules
std::string PlanRules::describe() const {
    std::ostringstream o;
    o << "enroll=";
    switch (enroll) {
        case Enroll::All: o << "all"; break;
        case Enroll::FirstPerSubject: o << "first-per-subject"; break;
        case Enroll::Indices:
            o << "indices(";
            for (size_t i = 0; i < enrollIndices.size(); ++i) o << (i ? "," : "") << enrollIndices[i];
            o << ")";
            break;
        case Enroll::RandomPerSubject: o << "random(" << enrollRandomK << "/subject)"; break;
    }
    o << "; genuine=";
    switch (genuine) {
        case Genuine::None: o << "none"; break;
        case Genuine::AllOrdered: o << "all-ordered"; break;
        case Genuine::AllUnordered: o << "all-unordered"; break;
        case Genuine::RandomPerEnroll: o << "random(" << genuineRandomK << "/enroll)"; break;
    }
    o << "; impostor=";
    switch (impostor) {
        case Impostor::None: o << "none"; break;
        case Impostor::All: o << "all"; break;
        case Impostor::FirstSample: o << "first-sample"; break;
        case Impostor::SelectedIndex: o << "index(" << impostorIndex << ")"; break;
        case Impostor::RandomPerEnroll: o << "random(" << impostorRandomK << "/enroll)"; break;
    }
    if (impostorSymmetric) o << ", symmetric";
    o << "; order=" << (shuffleOrder ? "shuffled" : "sequential") << "; seed=" << seed;
    return o.str();
}

PlanRules PlanRules::preset(Preset p) {
    PlanRules r;
    switch (p) {
        case Preset::FvcProtocol:  // FVC2000~2004: 본인은 같은 손가락 i<j, 타인은 첫 영상끼리
            r.enroll = Enroll::All;
            r.genuine = Genuine::AllUnordered;
            r.impostor = Impostor::FirstSample;
            r.impostorSymmetric = true;
            break;
        case Preset::AllPairs:  // 가능한 모든 순서쌍 (통계적으로 가장 완전)
            r.enroll = Enroll::All;
            r.genuine = Genuine::AllOrdered;
            r.impostor = Impostor::All;
            break;
        case Preset::KnbtcLike:  // 손가락당 1장 등록, 나머지 영상은 모두 인식용
            r.enroll = Enroll::FirstPerSubject;
            r.genuine = Genuine::AllOrdered;
            r.impostor = Impostor::All;
            break;
        case Preset::Custom: break;
    }
    return r;
}

}  // namespace fpe

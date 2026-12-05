#include "eval/EnrollRule.h"

#include "eval/EnrollAll.h"
#include "eval/EnrollFirst.h"
#include "eval/EnrollRandom.h"
#include "eval/EnrollSelected.h"

namespace fpe {

std::unique_ptr<EnrollRule> EnrollRule::create(const PlanRules& r) {
    switch (r.enroll) {
        case PlanRules::Enroll::All: return std::make_unique<EnrollAll>();
        case PlanRules::Enroll::FirstPerSubject: return std::make_unique<EnrollFirst>();
        case PlanRules::Enroll::Indices: return std::make_unique<EnrollSelected>(r.enrollIndices);
        case PlanRules::Enroll::RandomPerSubject: return std::make_unique<EnrollRandom>(r.enrollRandomK);
    }
    return std::make_unique<EnrollAll>();
}

}  // namespace fpe

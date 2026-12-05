#include "eval/GenuineRule.h"

#include "eval/GenuineAllOrdered.h"
#include "eval/GenuineAllUnordered.h"
#include "eval/GenuineNone.h"
#include "eval/GenuineRandom.h"

namespace fpe {

std::unique_ptr<GenuineRule> GenuineRule::create(const PlanRules& r) {
    switch (r.genuine) {
        case PlanRules::Genuine::None: return std::make_unique<GenuineNone>();
        case PlanRules::Genuine::AllOrdered: return std::make_unique<GenuineAllOrdered>();
        case PlanRules::Genuine::AllUnordered: return std::make_unique<GenuineAllUnordered>();
        case PlanRules::Genuine::RandomPerEnroll: return std::make_unique<GenuineRandom>(r.genuineRandomK);
    }
    return std::make_unique<GenuineNone>();
}

}  // namespace fpe

#include "eval/ImpostorRule.h"

#include "eval/ImpostorAll.h"
#include "eval/ImpostorNone.h"
#include "eval/ImpostorRandom.h"
#include "eval/ImpostorSelectedImpression.h"

namespace fpe {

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

}  // namespace fpe

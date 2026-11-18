// Test plan: which images are enrolled, which comparisons are made, and in which (randomized) order.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "eval/database.h"

namespace fpe {

// Deterministic PRNG (SplitMix64). std::shuffle / distributions differ between standard libraries, so the
// evaluator uses its own primitives to make "random" plans reproducible from the seed on any build.
class Rng {
public:
    explicit Rng(uint64_t seed) : s_(seed) {}
    uint64_t next();
    uint64_t below(uint64_t n);  // uniform in [0, n)
    template <typename T>
    void shuffle(std::vector<T>& v) {
        for (size_t i = v.size(); i > 1; --i) std::swap(v[i - 1], v[static_cast<size_t>(below(i))]);
    }

private:
    uint64_t s_;
};

struct PlanRules {
    enum class Enroll { All, FirstPerSubject, Indices, RandomPerSubject };
    enum class Genuine { None, AllOrdered, AllUnordered, RandomPerEnroll };
    enum class Impostor { None, All, FirstSample, SelectedIndex, RandomPerEnroll };

    Enroll enroll = Enroll::All;
    std::vector<int> enrollIndices{1};  // impression numbers for Enroll::Indices
    int enrollRandomK = 1;

    Genuine genuine = Genuine::AllOrdered;
    int genuineRandomK = 3;

    Impostor impostor = Impostor::All;
    int impostorIndex = 1;      // impression number for Impostor::SelectedIndex
    int impostorRandomK = 10;
    bool impostorSymmetric = false;  // skip (b,a) when (a,b) is planned and both are enrolled

    bool shuffleOrder = true;  // randomize execution order so the algorithm cannot infer pairs from call order
    uint64_t seed = 20261118;

    std::string describe() const;  // human-readable, for reports
};

// Named presets shown in the UI.
enum class PlanPreset { FvcProtocol, AllPairs, KnbtcLike, Custom };
PlanRules presetRules(PlanPreset p);

struct Comparison {
    int enroll = -1;  // sample index (template made with KISA_Enroll)
    int probe = -1;   // sample index (template made with KISA_Attempt)
    bool genuine = false;
};

struct Plan {
    std::vector<int> enrollSamples;   // execution order
    std::vector<int> probeSamples;    // execution order
    std::vector<Comparison> comparisons;  // execution order
    std::string source;               // "generated: ..." or "loaded: <file>"
    uint64_t seed = 0;
    std::string rulesText;
    size_t excludedIdentical = 0;     // pairs dropped because both images have identical content

    size_t genuineCount() const;
    size_t impostorCount() const;
};

// Generates a plan from rules. Comparisons never pair an image with itself.
Plan generatePlan(const Database& db, const PlanRules& rules);

// Partial evaluation: keeps comparisons [first, last] (1-based, execution order) and only the templates they need.
Plan slicePlan(const Plan& plan, size_t nSamples, size_t first, size_t last);

// CSV round trip. The file keeps the execution order, so a loaded plan reproduces the run exactly.
// A loaded file may contain any subset of pairs (partial evaluation); `kind` may be omitted (derived from subjects).
bool savePlan(const Plan& plan, const Database& db, const fs::path& file, std::string* error);
bool loadPlan(const Database& db, const fs::path& file, Plan& plan, std::string* error, bool reshuffle = false,
              uint64_t seed = 0);

}  // namespace fpe

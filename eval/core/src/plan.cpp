#include "eval/plan.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>

namespace fpe {

uint64_t Rng::next() {
    uint64_t z = (s_ += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

uint64_t Rng::below(uint64_t n) {
    if (n <= 1) return 0;
    // rejection sampling: unbiased
    const uint64_t lim = UINT64_MAX - UINT64_MAX % n;
    uint64_t r;
    do r = next();
    while (r >= lim);
    return r % n;
}

std::string PlanRules::describe() const {
    std::ostringstream o;
    o << "enroll=";
    switch (enroll) {
        case Enroll::All: o << "all"; break;
        case Enroll::FirstPerSubject: o << "first-per-subject"; break;
        case Enroll::Indices: {
            o << "indices(";
            for (size_t i = 0; i < enrollIndices.size(); ++i) o << (i ? "," : "") << enrollIndices[i];
            o << ")";
            break;
        }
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

PlanRules presetRules(PlanPreset p) {
    PlanRules r;
    switch (p) {
        case PlanPreset::FvcProtocol:  // FVC2000-2004: genuine i<j within a finger, impostor first vs first
            r.enroll = PlanRules::Enroll::All;
            r.genuine = PlanRules::Genuine::AllUnordered;
            r.impostor = PlanRules::Impostor::FirstSample;
            r.impostorSymmetric = true;
            break;
        case PlanPreset::AllPairs:  // every ordered pair (most statistically complete)
            r.enroll = PlanRules::Enroll::All;
            r.genuine = PlanRules::Genuine::AllOrdered;
            r.impostor = PlanRules::Impostor::All;
            break;
        case PlanPreset::KnbtcLike:  // one enrollment per finger, every other image as probe
            r.enroll = PlanRules::Enroll::FirstPerSubject;
            r.genuine = PlanRules::Genuine::AllOrdered;
            r.impostor = PlanRules::Impostor::All;
            break;
        case PlanPreset::Custom: break;
    }
    return r;
}

size_t Plan::genuineCount() const {
    return static_cast<size_t>(std::count_if(comparisons.begin(), comparisons.end(), [](const Comparison& c) { return c.genuine; }));
}
size_t Plan::impostorCount() const { return comparisons.size() - genuineCount(); }

namespace {
void deriveTemplateSets(Plan& plan, size_t nSamples, bool shuffle, Rng& rng) {
    std::vector<char> e(nSamples, 0), p(nSamples, 0);
    for (const auto& c : plan.comparisons) e[c.enroll] = 1, p[c.probe] = 1;
    plan.enrollSamples.clear();
    plan.probeSamples.clear();
    for (size_t i = 0; i < nSamples; ++i) {
        if (e[i]) plan.enrollSamples.push_back(static_cast<int>(i));
        if (p[i]) plan.probeSamples.push_back(static_cast<int>(i));
    }
    if (shuffle) {
        rng.shuffle(plan.enrollSamples);
        rng.shuffle(plan.probeSamples);
    }
}
}  // namespace

Plan generatePlan(const Database& db, const PlanRules& r) {
    Plan plan;
    plan.seed = r.seed;
    plan.rulesText = r.describe();
    plan.source = "generated";
    Rng rng(r.seed);
    const auto& S = db.samples();

    // 1. enrollment set
    std::vector<int> enrolled;
    std::vector<char> isEnrolled(S.size(), 0);
    for (const auto& sub : db.subjects()) {
        std::vector<int> list = db.samplesOf(sub);
        std::vector<int> pick;
        switch (r.enroll) {
            case PlanRules::Enroll::All: pick = list; break;
            case PlanRules::Enroll::FirstPerSubject:
                if (!list.empty()) pick.push_back(list.front());
                break;
            case PlanRules::Enroll::Indices:
                for (int i : list)
                    if (std::find(r.enrollIndices.begin(), r.enrollIndices.end(), S[i].index) != r.enrollIndices.end())
                        pick.push_back(i);
                break;
            case PlanRules::Enroll::RandomPerSubject: {
                rng.shuffle(list);
                list.resize(std::min<size_t>(list.size(), static_cast<size_t>(std::max(0, r.enrollRandomK))));
                std::sort(list.begin(), list.end());
                pick = list;
                break;
            }
        }
        for (int i : pick) enrolled.push_back(i), isEnrolled[i] = 1;
    }

    std::set<std::pair<int, int>> planned;
    auto add = [&](int e, int p, bool g) {
        if (e == p) return;  // never compare an image with itself
        if (db.sameContent(e, p)) {  // ... nor with a copy of itself stored under another name
            ++plan.excludedIdentical;
            return;
        }
        if (!planned.insert({e, p}).second) return;
        plan.comparisons.push_back({e, p, g});
    };

    // 2. genuine comparisons
    for (int e : enrolled) {
        std::vector<int> cand;
        for (int p : db.samplesOf(S[e].subject))
            if (p != e) cand.push_back(p);
        switch (r.genuine) {
            case PlanRules::Genuine::None: cand.clear(); break;
            case PlanRules::Genuine::AllOrdered: break;
            case PlanRules::Genuine::AllUnordered:
                cand.erase(std::remove_if(cand.begin(), cand.end(), [&](int p) { return isEnrolled[p] && p < e; }), cand.end());
                break;
            case PlanRules::Genuine::RandomPerEnroll:
                rng.shuffle(cand);
                cand.resize(std::min<size_t>(cand.size(), static_cast<size_t>(std::max(0, r.genuineRandomK))));
                std::sort(cand.begin(), cand.end());
                break;
        }
        for (int p : cand) add(e, p, true);
    }

    // 3. impostor comparisons
    auto firstOf = [&](const std::string& sub, int index) -> int {
        for (int i : db.samplesOf(sub))
            if (index <= 0 ? true : S[i].index == index) return i;
        return -1;
    };
    for (int e : enrolled) {
        std::vector<int> cand;
        switch (r.impostor) {
            case PlanRules::Impostor::None: break;
            case PlanRules::Impostor::All:
            case PlanRules::Impostor::RandomPerEnroll:
                for (size_t p = 0; p < S.size(); ++p)
                    if (S[p].subject != S[e].subject) cand.push_back(static_cast<int>(p));
                break;
            case PlanRules::Impostor::FirstSample:
            case PlanRules::Impostor::SelectedIndex: {
                const int idx = r.impostor == PlanRules::Impostor::FirstSample ? 0 : r.impostorIndex;
                if (firstOf(S[e].subject, idx) != e) break;  // only the selected impression of each finger
                for (const auto& sub : db.subjects())
                    if (sub != S[e].subject)
                        if (int p = firstOf(sub, idx); p >= 0) cand.push_back(p);
                break;
            }
        }
        if (r.impostor == PlanRules::Impostor::RandomPerEnroll) {
            rng.shuffle(cand);
            cand.resize(std::min<size_t>(cand.size(), static_cast<size_t>(std::max(0, r.impostorRandomK))));
            std::sort(cand.begin(), cand.end());
        }
        if (r.impostorSymmetric)
            cand.erase(std::remove_if(cand.begin(), cand.end(), [&](int p) { return isEnrolled[p] && p < e; }), cand.end());
        for (int p : cand) add(e, p, false);
    }

    if (r.shuffleOrder) rng.shuffle(plan.comparisons);
    deriveTemplateSets(plan, S.size(), r.shuffleOrder, rng);
    return plan;
}

Plan slicePlan(const Plan& plan, size_t nSamples, size_t first, size_t last) {
    Plan out = plan;
    first = std::max<size_t>(1, first);
    last = std::min(last, plan.comparisons.size());
    out.comparisons.clear();
    if (first <= last)
        out.comparisons.assign(plan.comparisons.begin() + (first - 1), plan.comparisons.begin() + last);
    // keep the original extraction order restricted to the templates still needed
    std::vector<char> e(nSamples, 0), p(nSamples, 0);
    for (const auto& c : out.comparisons) e[c.enroll] = 1, p[c.probe] = 1;
    out.enrollSamples.clear();
    out.probeSamples.clear();
    for (int s : plan.enrollSamples)
        if (e[s]) out.enrollSamples.push_back(s);
    for (int s : plan.probeSamples)
        if (p[s]) out.probeSamples.push_back(s);
    out.rulesText = plan.rulesText + "; partial " + std::to_string(first) + "-" + std::to_string(last) + " of " +
                    std::to_string(plan.comparisons.size());
    return out;
}

bool savePlan(const Plan& plan, const Database& db, const fs::path& file, std::string* error) {
    std::ostringstream o;
    o << "# fpeval plan v1\n";
    o << "# database," << csvEscape(toUtf8(db.root())) << "\n";
    o << "# rules," << csvEscape(plan.rulesText) << "\n";
    o << "# seed," << plan.seed << "\n";
    o << "# enroll_order";
    for (int i : plan.enrollSamples) o << ',' << csvEscape(db.samples()[i].id);
    o << "\n# probe_order";
    for (int i : plan.probeSamples) o << ',' << csvEscape(db.samples()[i].id);
    o << "\nkind,enroll,probe\n";
    for (const auto& c : plan.comparisons)
        o << (c.genuine ? 'G' : 'I') << ',' << csvEscape(db.samples()[c.enroll].id) << ','
          << csvEscape(db.samples()[c.probe].id) << '\n';
    if (!writeTextFile(file, o.str())) {
        if (error) *error = "cannot write " + toUtf8(file);
        return false;
    }
    return true;
}

bool loadPlan(const Database& db, const fs::path& file, Plan& plan, std::string* error, bool reshuffle, uint64_t seed) {
    std::ifstream f(file, std::ios::binary);
    if (!f) {
        if (error) *error = "cannot open " + toUtf8(file);
        return false;
    }
    plan = Plan{};
    plan.source = "loaded: " + toUtf8(file.filename());
    std::vector<int> enrollOrder, probeOrder;
    std::string line;
    int kindCol = -1, enrollCol = 0, probeCol = 1, lineNo = 0;
    bool header = false;
    std::set<std::pair<int, int>> seen;
    auto bad = [&](const std::string& m) {
        if (error) *error = toUtf8(file.filename()) + ":" + std::to_string(lineNo) + ": " + m;
        return false;
    };
    while (std::getline(f, line)) {
        ++lineNo;
        if (lineNo == 1 && line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) line.erase(0, 3);  // BOM
        line = trim(line);
        if (line.empty()) continue;
        auto cols = csvSplit(line);
        if (line[0] == '#') {
            std::string key = trim(cols[0].substr(1));
            if (key == "rules" && cols.size() > 1) plan.rulesText = cols[1];
            else if (key == "seed" && cols.size() > 1) plan.seed = std::stoull(cols[1]);
            else if (key == "enroll_order" || key == "probe_order") {
                for (size_t i = 1; i < cols.size(); ++i) {
                    int s = db.findSample(trim(cols[i]));
                    if (s < 0) return bad("unknown sample '" + cols[i] + "'");
                    (key == "enroll_order" ? enrollOrder : probeOrder).push_back(s);
                }
            }
            continue;
        }
        if (!header) {
            header = true;
            std::vector<std::string> lc;
            for (auto& c : cols) lc.push_back(toLower(trim(c)));
            auto col = [&](const char* n) { return int(std::find(lc.begin(), lc.end(), n) - lc.begin()); };
            if (col("enroll") < static_cast<int>(lc.size()) && col("probe") < static_cast<int>(lc.size())) {
                enrollCol = col("enroll");
                probeCol = col("probe");
                kindCol = col("kind") < static_cast<int>(lc.size()) ? col("kind") : -1;
                continue;  // it was a header row
            }
            // no header: "enroll,probe" pairs
        }
        if (static_cast<int>(cols.size()) <= std::max(enrollCol, probeCol)) return bad("expected enroll,probe columns");
        int e = db.findSample(trim(cols[enrollCol])), p = db.findSample(trim(cols[probeCol]));
        if (e < 0) return bad("unknown sample '" + cols[enrollCol] + "'");
        if (p < 0) return bad("unknown sample '" + cols[probeCol] + "'");
        if (e == p) return bad("an image cannot be compared with itself (" + cols[enrollCol] + ")");
        if (db.sameContent(e, p)) {  // identical files under two names
            ++plan.excludedIdentical;
            continue;
        }
        bool g = db.samples()[e].subject == db.samples()[p].subject;
        if (kindCol >= 0 && kindCol < static_cast<int>(cols.size())) {
            std::string k = toLower(trim(cols[kindCol]));
            if ((k == "g" || k == "genuine") != g) return bad("kind '" + cols[kindCol] + "' contradicts the subjects");
        }
        if (!seen.insert({e, p}).second) continue;  // duplicate pair
        plan.comparisons.push_back({e, p, g});
    }
    if (plan.comparisons.empty()) {
        if (error) *error = "no comparisons in " + toUtf8(file);
        return false;
    }
    Rng rng(reshuffle ? seed : plan.seed);
    if (reshuffle) {
        plan.seed = seed;
        rng.shuffle(plan.comparisons);
    }
    deriveTemplateSets(plan, db.samples().size(), reshuffle, rng);
    // keep the saved extraction order when it covers exactly the needed samples
    auto sameSet = [](std::vector<int> a, std::vector<int> b) {
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        return a == b;
    };
    if (!reshuffle && sameSet(enrollOrder, plan.enrollSamples)) plan.enrollSamples = enrollOrder;
    if (!reshuffle && sameSet(probeOrder, plan.probeSamples)) plan.probeSamples = probeOrder;
    if (plan.rulesText.empty()) plan.rulesText = "pair list";
    return true;
}

}  // namespace fpe

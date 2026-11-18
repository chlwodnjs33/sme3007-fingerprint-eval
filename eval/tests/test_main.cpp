// Unit tests of the evaluator core (metrics against hand-computed values, plan rules, ZIP).
#include <cmath>
#include <cstdio>
#include <string>

#include "eval/metrics.h"
#include "eval/plan.h"
#include "eval/zip.h"

using namespace fpe;

namespace {
int g_fail = 0, g_pass = 0;

void check(bool ok, const char* expr, const char* file, int line) {
    if (ok) ++g_pass;
    else {
        ++g_fail;
        std::printf("FAIL %s:%d  %s\n", file, line, expr);
    }
}
#define CHECK(x) check((x), #x, __FILE__, __LINE__)
#define NEAR(a, b) check(std::fabs((a) - (b)) < 1e-9, #a " == " #b, __FILE__, __LINE__)

std::vector<ScoredAttempt> make(std::initializer_list<double> gen, std::initializer_list<double> imp) {
    std::vector<ScoredAttempt> v;
    for (double s : gen) v.push_back({true, AttemptOutcome::Ok, s});
    for (double s : imp) v.push_back({false, AttemptOutcome::Ok, s});
    return v;
}

void testPerfectSeparation() {
    Metrics m = computeMetrics(make({0.9, 0.8}, {0.1, 0.2}), 4, 0, 4, 0);
    CHECK(m.eer.exact);
    NEAR(m.eer.eer, 0.0);
    NEAR(m.zeroFmr.value, 0.0);
    NEAR(m.zeroFnmr.value, 0.0);
    NEAR(m.fmr100.value, 0.0);
    NEAR(m.eerStar.eer, 0.0);
}

void testExactCrossing() {
    // FMR: t=.2:1 .3:2/3 .4:2/3 .6:1/3 .7:1/3 .8:0 ; FNMR: 0 0 1/3 1/3 2/3 2/3  -> equal at t=.6
    Metrics m = computeMetrics(make({0.3, 0.6, 0.8}, {0.2, 0.4, 0.7}), 6, 0, 6, 0);
    CHECK(m.eer.exact);
    NEAR(m.eer.eer, 1.0 / 3);
    NEAR(m.eer.t1, 0.6);
}

void testFvcEstimate() {
    // thresholds .1 .5 .6 .9 .95: FMR 1 .5 .5 0 0, FNMR 0 0 1/3 1/3 2/3
    // t1 = .6 (FNMR<=FMR), t2 = .9 (FNMR>=FMR); sums .833 > .333 -> [FMR(t2), FNMR(t2)] = [0, 1/3]
    Metrics m = computeMetrics(make({0.5, 0.9, 0.95}, {0.1, 0.6}), 5, 0, 5, 0);
    CHECK(!m.eer.exact);
    NEAR(m.eer.t1, 0.6);
    NEAR(m.eer.t2, 0.9);
    NEAR(m.eer.low, 0.0);
    NEAR(m.eer.high, 1.0 / 3);
    NEAR(m.eer.eer, 1.0 / 6);
    NEAR(m.zeroFmr.value, 1.0 / 3);  // lowest FNMR with FMR = 0 (t = .9)
    NEAR(m.zeroFnmr.value, 0.5);     // lowest FMR with FNMR = 0 (t = .5)
}

void testFailures() {
    // one genuine attempt without enrollment template, one impostor match failure
    std::vector<ScoredAttempt> v = make({0.8, 0.9, 0.3}, {0.1, 0.2});
    v.push_back({true, AttemptOutcome::EnrollFailure, 0});
    v.push_back({false, AttemptOutcome::MatchFailure, 0});
    Metrics m = computeMetrics(v, 10, 1, 10, 0);
    CHECK(m.nG == 4 && m.nGEF == 1 && m.nGMF == 0 && m.nGAttempted == 3);
    CHECK(m.nI == 3 && m.nIMF == 1 && m.nIAttempted == 3 && m.nIOk == 2);
    NEAR(m.fte, 0.1);
    NEAR(m.rejImpostor, 1.0 / 3);
    NEAR(m.rejGenuine, 0.0);
    // FNMR never below 1/4 (the enrollment failure) -> ZeroFNMR undefined
    CHECK(!m.zeroFnmr.defined());
    for (const auto& p : m.curve) CHECK(p.fnmr >= 0.25 - 1e-12);
    // FMR denominator includes the failed impostor attempt: at t=.1 FMR = 2/3
    NEAR(m.curve.front().fmr, 2.0 / 3);
    // EER* uses successful comparisons only: genuine {.3,.8,.9} vs impostor {.1,.2} separate perfectly
    NEAR(m.eerStar.eer, 0.0);
    // a probe failure counted as match failure moves it from N_EF to N_MF
    std::vector<ScoredAttempt> w = make({0.8}, {0.1});
    w.push_back({true, AttemptOutcome::ProbeFailure, 0});
    MetricOptions o;
    o.probeFailure = MetricOptions::ProbeFailure::AsMatchFailure;
    Metrics m2 = computeMetrics(w, 2, 0, 2, 1, o);
    CHECK(m2.nGEF == 0 && m2.nGMF == 1);
    NEAR(m2.fta, 0.5);
}

void testFmr100() {
    // 200 impostors at 0.00..0.199 (step 0.001), genuine 0.15 and 0.5: FMR <= 1% needs t > 0.197 -> genuine 0.15 rejected
    std::vector<ScoredAttempt> v;
    for (int i = 0; i < 200; ++i) v.push_back({false, AttemptOutcome::Ok, i / 1000.0});
    v.push_back({true, AttemptOutcome::Ok, 0.15});
    v.push_back({true, AttemptOutcome::Ok, 0.5});
    Metrics m = computeMetrics(v, 0, 0, 0, 0);
    NEAR(m.fmr100.value, 0.5);
    CHECK(m.fmr100.threshold > 0.197 && m.fmr100.threshold <= 0.5);
    NEAR(m.zeroFmr.value, 0.5);
}

void testPlanRules() {
    // synthetic database: 4 subjects x 3 impressions (no files needed for plan generation)
    struct FakeDb : Database {};
    Database db;
    fs::path tmp = fs::temp_directory_path() / "fpeval_test_db";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp, ec);
    for (int s = 1; s <= 4; ++s)
        for (int k = 1; k <= 3; ++k) writeTextFile(tmp / (std::to_string(100 + s) + "_" + std::to_string(k) + ".raw"), "x");
    std::string err;
    CHECK(db.scan(tmp, NamingScheme::Auto, &err));
    CHECK(db.subjects().size() == 4 && db.samples().size() == 12);

    Plan fvc = generatePlan(db, presetRules(PlanPreset::FvcProtocol));
    CHECK(fvc.genuineCount() == 4 * 3);       // C(3,2) per subject
    CHECK(fvc.impostorCount() == 4 * 3 / 2);  // first impressions, i<j
    Plan all = generatePlan(db, presetRules(PlanPreset::AllPairs));
    CHECK(all.genuineCount() == 4 * 3 * 2);   // ordered pairs within subject
    CHECK(all.impostorCount() == 12 * 9);     // every image vs every image of other subjects
    for (const auto& c : all.comparisons) CHECK(c.enroll != c.probe);

    // reproducibility: same seed -> same order; save/load round trip keeps it
    PlanRules r = presetRules(PlanPreset::AllPairs);
    r.impostor = PlanRules::Impostor::RandomPerEnroll;
    r.impostorRandomK = 2;
    Plan a = generatePlan(db, r), b = generatePlan(db, r);
    bool same = a.comparisons.size() == b.comparisons.size();
    for (size_t i = 0; same && i < a.comparisons.size(); ++i)
        same = a.comparisons[i].enroll == b.comparisons[i].enroll && a.comparisons[i].probe == b.comparisons[i].probe;
    CHECK(same);
    CHECK(savePlan(a, db, tmp / "plan.csv", &err));
    Plan c;
    CHECK(loadPlan(db, tmp / "plan.csv", c, &err));
    same = c.comparisons.size() == a.comparisons.size();
    for (size_t i = 0; same && i < a.comparisons.size(); ++i)
        same = a.comparisons[i].enroll == c.comparisons[i].enroll && a.comparisons[i].probe == c.comparisons[i].probe &&
               a.comparisons[i].genuine == c.comparisons[i].genuine;
    CHECK(same);
    CHECK(c.enrollSamples == a.enrollSamples);

    // partial evaluation from a plain pair list; self comparisons are rejected
    writeTextFile(tmp / "pairs.csv", "101_1,101_2\n101_1,102_3\n");
    Plan p;
    CHECK(loadPlan(db, tmp / "pairs.csv", p, &err));
    CHECK(p.comparisons.size() == 2 && p.genuineCount() == 1);
    writeTextFile(tmp / "self.csv", "enroll,probe\n101_1,101_1\n");
    CHECK(!loadPlan(db, tmp / "self.csv", p, &err));

    // partial evaluation by execution order: comparisons 5..10 only, templates restricted to what they need
    Plan s = slicePlan(all, db.samples().size(), 5, 10);
    CHECK(s.comparisons.size() == 6);
    same = true;
    for (size_t i = 0; i < 6; ++i) same = same && s.comparisons[i].enroll == all.comparisons[i + 4].enroll &&
                                       s.comparisons[i].probe == all.comparisons[i + 4].probe;
    CHECK(same);
    CHECK(s.enrollSamples.size() <= 6 && s.probeSamples.size() <= 6);
    CHECK(slicePlan(all, db.samples().size(), 1, 1000000).comparisons.size() == all.comparisons.size());

    // identical image content under two names is never paired (all files above contain "x")
    CHECK(db.computeContentHashes() == db.samples().size() - 1);
    Plan none = generatePlan(db, presetRules(PlanPreset::AllPairs));
    CHECK(none.comparisons.empty() && none.excludedIdentical == all.comparisons.size());
    fs::remove_all(tmp, ec);
}

void testZipCrc() {
    CHECK(crc32("123456789", 9) == 0xCBF43926u);  // standard check value
    ZipWriter z;
    z.add("a.txt", "hello");
    auto bytes = z.finish();
    CHECK(bytes.size() > 30 && bytes[0] == 'P' && bytes[1] == 'K');
}
}  // namespace

int main() {
    testPerfectSeparation();
    testExactCrossing();
    testFvcEstimate();
    testFailures();
    testFmr100();
    testPlanRules();
    testZipCrc();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

// 평가 엔진 단위 테스트: 지표(손으로 계산한 값과 비교), 시험 규칙, 파일 형식, 예외 처리.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <sstream>
#include <string>

#include "eval/Accumulator.h"
#include "eval/CallRecord.h"
#include "eval/Chart.h"
#include "eval/Csv.h"
#include "eval/EerEstimator.h"
#include "eval/Errors.h"
#include "eval/ImageReader.h"
#include "eval/ImpostorNone.h"
#include "eval/ImpostorSelectedImpression.h"
#include "eval/IniFile.h"
#include "eval/KoreanMessageTranslator.h"
#include "eval/MetricsCalculator.h"
#include "eval/PlanFile.h"
#include "eval/PlanGenerator.h"
#include "eval/Protocol.h"
#include "eval/RawReader.h"
#include "eval/ReportDocument.h"
#include "eval/Sha256.h"
#include "eval/StatusCounts.h"
#include "eval/TextMarkup.h"
#include "eval/TiffReader.h"
#include "eval/ZipWriter.h"

using namespace fpe;

namespace {
int g_failed = 0, g_passed = 0;

void check(bool ok, const char* expression, const char* file, int line) {
    if (ok) {
        ++g_passed;
    } else {
        ++g_failed;
        std::printf("FAIL %s:%d  %s\n", file, line, expression);
    }
}
#define CHECK(x) check((x), #x, __FILE__, __LINE__)
#define NEAR(a, b) check(std::fabs((a) - (b)) < 1e-9, #a " == " #b, __FILE__, __LINE__)
// 식이 ExceptionType 예외를 던지는지 확인
#define CHECK_THROWS(expression, ExceptionType)             \
    do {                                                    \
        bool thrown = false;                                \
        try {                                               \
            expression;                                     \
        } catch (const ExceptionType&) {                    \
            thrown = true;                                  \
        }                                                   \
        check(thrown, #expression " throws " #ExceptionType, __FILE__, __LINE__); \
    } while (0)

std::vector<ScoredAttempt> attempts(std::initializer_list<double> genuine, std::initializer_list<double> impostor) {
    std::vector<ScoredAttempt> v;
    for (double s : genuine) v.push_back({true, AttemptOutcome::Ok, s});
    for (double s : impostor) v.push_back({false, AttemptOutcome::Ok, s});
    return v;
}

TemplateCounts counts(size_t enrolled, size_t enrollFailed, size_t probes, size_t probeFailed) {
    TemplateCounts c;
    c.enrolled = enrolled, c.enrollFailed = enrollFailed, c.probes = probes, c.probeFailed = probeFailed;
    return c;
}

// ================================================================== 성능 지표
void testPerfectSeparation() {
    const Metrics m = MetricsCalculator().compute(attempts({0.9, 0.8}, {0.1, 0.2}), counts(4, 0, 4, 0));
    CHECK(m.eer.exact);
    NEAR(m.eer.eer, 0.0);
    NEAR(m.zeroFmr.value, 0.0);
    NEAR(m.zeroFnmr.value, 0.0);
    NEAR(m.fmr100.value, 0.0);
    NEAR(m.eerStar.eer, 0.0);
}

void testExactCrossing() {
    // FMR: t=.2:1 .3:2/3 .4:2/3 .6:1/3 .7:1/3 .8:0 ; FNMR: 0 0 1/3 1/3 2/3 2/3  -> t=.6 에서 같다
    const Metrics m = MetricsCalculator().compute(attempts({0.3, 0.6, 0.8}, {0.2, 0.4, 0.7}), counts(6, 0, 6, 0));
    CHECK(m.eer.exact);
    NEAR(m.eer.eer, 1.0 / 3);
    NEAR(m.eer.t1, 0.6);
}

void testFvcEstimate() {
    // 임계값 .1 .5 .6 .9 .95: FMR 1 .5 .5 0 0, FNMR 0 0 1/3 1/3 2/3
    // t1 = .6 (FNMR<=FMR), t2 = .9 (FNMR>=FMR); 합 .833 > .333 -> [FMR(t2), FNMR(t2)] = [0, 1/3]
    const Metrics m = MetricsCalculator().compute(attempts({0.5, 0.9, 0.95}, {0.1, 0.6}), counts(5, 0, 5, 0));
    CHECK(!m.eer.exact);
    NEAR(m.eer.t1, 0.6);
    NEAR(m.eer.t2, 0.9);
    NEAR(m.eer.low, 0.0);
    NEAR(m.eer.high, 1.0 / 3);
    NEAR(m.eer.eer, 1.0 / 6);
    NEAR(m.zeroFmr.value, 1.0 / 3);  // FMR = 0 에서 최저 FNMR (t = .9)
    NEAR(m.zeroFnmr.value, 0.5);     // FNMR = 0 에서 최저 FMR (t = .5)
}

void testEerEstimatorPolymorphism() {
    // 같은 곡선에 대해 기반 클래스 포인터로 두 방법을 부른다
    const std::vector<ErrorPoint> curve = {{0.1, 1.0, 0.0}, {0.5, 0.6, 0.2}, {0.7, 0.2, 0.4}, {0.9, 0.0, 1.0}};
    std::unique_ptr<EerEstimator> fvc = EerEstimator::create(MetricOptions::EerMethod::FvcEstimate);
    std::unique_ptr<EerEstimator> interpolated = EerEstimator::create(MetricOptions::EerMethod::Interpolated);
    const EerResult a = fvc->estimate(curve), b = interpolated->estimate(curve);
    NEAR(a.t1, 0.5);
    NEAR(a.t2, 0.7);
    // 보간: d0 = 0.2-0.6 = -0.4, d1 = 0.4-0.2 = 0.2 -> a = 2/3, FMR = 0.6-0.4*2/3, FNMR = 0.2+0.2*2/3 (둘 다 1/3)
    NEAR(b.eer, 1.0 / 3);
    CHECK(fvc->name() != interpolated->name());
    // 교차 구간이 없으면 보간 방법도 기반 클래스(FVC) 결과를 돌려준다
    const std::vector<ErrorPoint> noCrossing = {{0.1, 0.5, 0.6}, {0.2, 0.4, 0.7}, {0.3, 0.3, 0.8}};
    const EerResult c = fvc->estimate(noCrossing), d = interpolated->estimate(noCrossing);
    NEAR(c.eer, d.eer);
}

void testFailures() {
    // 등록 템플릿이 없는 본인 시도 1번, 매칭 실패한 타인 시도 1번
    std::vector<ScoredAttempt> v = attempts({0.8, 0.9, 0.3}, {0.1, 0.2});
    v.push_back({true, AttemptOutcome::EnrollFailure, 0});
    v.push_back({false, AttemptOutcome::MatchFailure, 0});
    const Metrics m = MetricsCalculator().compute(v, counts(10, 1, 10, 0));
    CHECK(m.nG == 4 && m.nGEF == 1 && m.nGMF == 0 && m.nGAttempted == 3);
    CHECK(m.nI == 3 && m.nIMF == 1 && m.nIAttempted == 3 && m.nIOk == 2);
    NEAR(m.fte, 0.1);
    NEAR(m.rejImpostor, 1.0 / 3);
    NEAR(m.rejGenuine, 0.0);
    // FNMR은 등록 실패(1/4) 아래로 내려가지 않는다 -> ZeroFNMR 정의되지 않음
    CHECK(!m.zeroFnmr.defined());
    for (const ErrorPoint& p : m.curve) CHECK(p.fnmr >= 0.25 - 1e-12);
    // FMR 분모에는 실패한 타인 시도도 들어간다: t=.1 에서 FMR = 2/3
    NEAR(m.curve.front().fmr, 2.0 / 3);
    // EER*은 성공한 비교만: 본인 {.3,.8,.9} vs 타인 {.1,.2} 완전 분리
    NEAR(m.eerStar.eer, 0.0);
    // 인식 템플릿 실패를 매칭 실패로 세면 N_EF에서 N_MF로 옮겨진다
    std::vector<ScoredAttempt> w = attempts({0.8}, {0.1});
    w.push_back({true, AttemptOutcome::ProbeFailure, 0});
    MetricOptions o;
    o.probeFailure = MetricOptions::ProbeFailure::AsMatchFailure;
    const Metrics m2 = MetricsCalculator(o).compute(w, counts(2, 0, 2, 1));
    CHECK(m2.nGEF == 0 && m2.nGMF == 1);
    NEAR(m2.fta, 0.5);
}

// 모든 등록이 실패한 알고리즘: 비교를 한 번도 못 했지만 계획된 시도는 있다
void testAllEnrollFailed() {
    const std::vector<ScoredAttempt> v = {{true, AttemptOutcome::EnrollFailure, 0}, {false, AttemptOutcome::EnrollFailure, 0}};
    const Metrics m = MetricsCalculator().compute(v, counts(2, 2, 2, 0));
    NEAR(m.fte, 1.0);
    CHECK(std::isnan(m.rejGenuine) && std::isnan(m.rejImpostor));  // 0/0 → N/A (0%가 아님)
    CHECK(m.curve.size() == 1);
    NEAR(m.curve.front().fmr, 0.0);   // 계획된 타인 시도 중 수락된 것 없음
    NEAR(m.curve.front().fnmr, 1.0);  // 계획된 본인 시도는 모두 실패
    CHECK(m.zeroFmr.defined());
    NEAR(m.zeroFmr.value, 1.0);
    NEAR(m.fmr100.value, 1.0);
    CHECK(!m.zeroFnmr.defined());
    CHECK(std::isnan(m.eer.eer));  // 교차점이 없어 EER은 정할 수 없다
}

void testFmr100() {
    // 타인 200개(0.000..0.199), 본인 0.15, 0.5: FMR <= 1% 이려면 t > 0.197 -> 본인 0.15는 거부
    std::vector<ScoredAttempt> v;
    for (int i = 0; i < 200; ++i) v.push_back({false, AttemptOutcome::Ok, i / 1000.0});
    v.push_back({true, AttemptOutcome::Ok, 0.15});
    v.push_back({true, AttemptOutcome::Ok, 0.5});
    const Metrics m = MetricsCalculator().compute(v, TemplateCounts{});
    NEAR(m.fmr100.value, 0.5);
    CHECK(m.fmr100.threshold > 0.197 && m.fmr100.threshold <= 0.5);
    NEAR(m.zeroFmr.value, 0.5);
}

void testFvcFirstBranch() {
    // 명세 p8의 첫 번째 경우: FNMR(t1) + FMR(t1) <= FNMR(t2) + FMR(t2) 이면 [EER_low, EER_high] = [FNMR(t1), FMR(t1)]
    // 본인 {.2 .6 .6 .9}, 타인 {.1 .65}. FNMR(t) = 본인 < t 의 비율, FMR(t) = 타인 >= t 의 비율
    //   t:     .1   .2   .6   .65  .9
    //   FMR:   1    1/2  1/2  1/2  0
    //   FNMR:  0    0    1/4  3/4  3/4
    // t1 = .6 (FNMR <= FMR 인 가장 큰 t), t2 = .65 (FNMR >= FMR 인 가장 작은 t)
    // 합: t1 → 1/4 + 1/2 = 3/4,  t2 → 3/4 + 1/2 = 5/4  → 첫 번째 경우: [1/4, 1/2], EER = 3/8
    const Metrics m = MetricsCalculator().compute(attempts({0.2, 0.6, 0.6, 0.9}, {0.1, 0.65}), counts(6, 0, 6, 0));
    CHECK(!m.eer.exact);
    NEAR(m.eer.t1, 0.6);
    NEAR(m.eer.t2, 0.65);
    NEAR(m.eer.low, 0.25);
    NEAR(m.eer.high, 0.5);
    NEAR(m.eer.eer, 0.375);
    // 같은 곡선에서 보간 방법: d(.6) = 1/4 - 1/2 = -1/4, d(.65) = 3/4 - 1/2 = 1/4 → 가운데에서 FMR = FNMR = 1/2
    MetricOptions o;
    o.eerMethod = MetricOptions::EerMethod::Interpolated;
    NEAR(MetricsCalculator(o).compute(attempts({0.2, 0.6, 0.6, 0.9}, {0.1, 0.65}), counts(6, 0, 6, 0)).eer.eer, 0.5);
}

void testFmr1000() {
    // 타인 2000개: 점수 0.0000, 0.0001, ..., 0.1999. FMR(t) = (타인 >= t 의 수) / 2000
    //   FMR <= 1 %   → 타인 20개 이하  → t >= 0.1980 (0.1980 ~ 0.1999 의 20개)
    //   FMR <= 0.1 % → 타인 2개 이하   → t >= 0.1998 (0.1998, 0.1999)
    //   FMR <= 0.01 % → 타인 0개 (1/2000 = 0.05 % 이므로) → t > 0.1999, 다음 임계값은 본인 0.5
    // 본인 {.1985 .5 .6 .7}:
    //   FMR100  : t = .1980 에서 본인 < t 없음      → 0
    //   FMR1000 : t = .1998 에서 본인 < t 는 .1985  → 1/4
    //   FMR10000: t = .5    에서 본인 < t 는 .1985  → 1/4
    std::vector<ScoredAttempt> v;
    for (int i = 0; i < 2000; ++i) v.push_back({false, AttemptOutcome::Ok, i / 10000.0});
    for (double s : {0.1985, 0.5, 0.6, 0.7}) v.push_back({true, AttemptOutcome::Ok, s});
    const Metrics m = MetricsCalculator().compute(v, TemplateCounts{});
    NEAR(m.fmr100.value, 0.0);
    NEAR(m.fmr100.threshold, 1980 / 10000.0);
    NEAR(m.fmr1000.value, 0.25);
    NEAR(m.fmr1000.threshold, 1998 / 10000.0);
    NEAR(m.fmr10000.value, 0.25);
    NEAR(m.fmr10000.threshold, 0.5);
}

// ================================================================== 리포트 도우미
void testTextMarkup() {
    const std::vector<TextMarkup::Span> spans = TextMarkup::parse("N_{G,MF} / N_{G}");
    CHECK(spans.size() == 4);
    CHECK(spans[0].text == "N" && !spans[0].subscript);
    CHECK(spans[1].text == "G,MF" && spans[1].subscript);
    CHECK(spans[2].text == " / N" && !spans[2].subscript);
    CHECK(spans[3].text == "G" && spans[3].subscript);
    CHECK(TextMarkup::toHtml("N_{EF} < 5 %") == "N<sub>EF</sub> &lt; 5 %");
    CHECK(TextMarkup::toPlain("REJ_{genuine}") == "REJ_genuine");
    CHECK(TextMarkup::toPlain("max{t | x}") == "max{t | x}");  // 밑줄 없는 중괄호는 그대로
    CHECK(TextMarkup::toPlain("a_{b") == "a_{b");              // 닫히지 않은 표기도 그대로
    CHECK(TextMarkup::parse("").empty());
}

void testStatusCounts() {
    Plan plan;
    plan.enrollSamples = {0, 1, 2};
    plan.probeSamples = {0};
    plan.comparisons = {{0, 1, false}, {1, 0, false}, {2, 0, false}};
    RunResult run;
    run.enrolls.resize(4);  // 영상 3번은 계획에 없다 (세지 않는다)
    run.attempts.resize(4);
    run.compares.resize(3);
    const CallStatus enrollStatus[] = {CallStatus::Ok, CallStatus::Timeout, CallStatus::Fail, CallStatus::Crash};
    for (int i = 0; i < 4; ++i) run.enrolls[i].done = true, run.enrolls[i].status = enrollStatus[i];
    run.attempts[0].done = true, run.attempts[0].status = CallStatus::ReadError;
    run.compares[0].done = true, run.compares[0].status = CallStatus::Ok;
    run.compares[1].done = true, run.compares[1].status = CallStatus::Skipped;
    // compares[2]는 아직 판정 전 (done = false)
    const StatusCounts s = StatusCounts::from(plan, run);
    using F = StatusCounts::Function;
    CHECK(s.calls() == 6 && s.calls(F::Enroll) == 3 && s.calls(F::Compare) == 2);
    CHECK(s.count(F::Enroll, CallStatus::Crash) == 0);  // 계획 밖 영상
    CHECK(s.total(CallStatus::Ok) == 2 && s.problems() == 1);
    CHECK(s.describe(F::Enroll) == "시간 초과 1, 실패 반환 1");  // 심각한 것부터
    CHECK(s.describe(F::Attempt) == "영상 읽기 실패 1");
    CHECK(s.describe() == "시간 초과 1, 영상 읽기 실패 1, 실패 반환 1, 미수행 1");
    CHECK(StatusCounts::from(Plan{}, RunResult{}).describe().empty());
    // 리포트 표의 판정 색
    CHECK(ReportDocument::toneOf("통과") == ReportDocument::Tone::Good);
    CHECK(ReportDocument::toneOf("결과 무효") == ReportDocument::Tone::Bad);
    CHECK(ReportDocument::toneOf("시간 초과 (TIMEOUT)") == ReportDocument::Tone::Bad);
    CHECK(ReportDocument::toneOf("실패 반환 (FAIL)") == ReportDocument::Tone::None);
}

// ================================================================== 시험 계획
fs::path makeTestDatabase() {
    // 손가락 4개 x 영상 3장 (계획 만들기에는 파일 내용이 필요 없다)
    const fs::path dir = fs::temp_directory_path() / "fpeval_test_db";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    for (int s = 1; s <= 4; ++s)
        for (int k = 1; k <= 3; ++k)
            writeTextFile(dir / (std::to_string(100 + s) + "_" + std::to_string(k) + ".raw"), std::to_string(s * 10 + k));
    return dir;
}

bool sameOrder(const Plan& a, const Plan& b) {
    if (a.comparisons.size() != b.comparisons.size()) return false;
    for (size_t i = 0; i < a.comparisons.size(); ++i)
        if (a.comparisons[i].enroll != b.comparisons[i].enroll || a.comparisons[i].probe != b.comparisons[i].probe ||
            a.comparisons[i].genuine != b.comparisons[i].genuine)
            return false;
    return true;
}

void testPlanRules() {
    const fs::path dir = makeTestDatabase();
    Database db;
    db.scan(dir, NamingScheme::Auto);
    CHECK(db.subjects().size() == 4 && db.samples().size() == 12);

    const Plan fvc = PlanGenerator(db, PlanRules::preset(PlanRules::Preset::FvcProtocol)).generate();
    CHECK(fvc.genuineCount() == 4 * 3);       // 손가락마다 C(3,2)
    CHECK(fvc.impostorCount() == 4 * 3 / 2);  // 첫 영상끼리, i<j
    const Plan all = PlanGenerator(db, PlanRules::preset(PlanRules::Preset::AllPairs)).generate();
    CHECK(all.genuineCount() == 4 * 3 * 2);  // 같은 손가락 안의 순서쌍
    CHECK(all.impostorCount() == 12 * 9);    // 모든 영상 x 다른 손가락의 모든 영상
    for (const Comparison& c : all.comparisons) CHECK(c.enroll != c.probe);
    const Plan knbtc = PlanGenerator(db, PlanRules::preset(PlanRules::Preset::KnbtcLike)).generate();
    CHECK(knbtc.enrollSamples.size() == 4);  // 손가락당 1장 등록

    // 재현성: 같은 seed -> 같은 순서, 저장 후 불러와도 같다
    PlanRules r = PlanRules::preset(PlanRules::Preset::AllPairs);
    r.impostor = PlanRules::Impostor::RandomPerEnroll;
    r.impostorRandomK = 2;
    const Plan a = PlanGenerator(db, r).generate(), b = PlanGenerator(db, r).generate();
    CHECK(sameOrder(a, b));
    CHECK(a.impostorCount() == 12 * 2);
    {  // 같은 생성기 객체를 다시 써도 같은 계획 (중복 기록 · 난수 상태가 남지 않는다)
        PlanGenerator gen(db, r);
        const Plan first = gen.generate(), second = gen.generate();
        CHECK(!first.comparisons.empty());
        CHECK(sameOrder(first, second) && sameOrder(first, a));
        CHECK(second.enrollSamples == first.enrollSamples);
    }
    PlanFile::save(a, db, dir / "plan.csv");
    const Plan c = PlanFile::load(db, dir / "plan.csv");
    CHECK(sameOrder(a, c));
    CHECK(c.enrollSamples == a.enrollSamples);
    r.seed += 1;  // seed가 바뀌면 순서가 달라진다
    CHECK(!sameOrder(a, PlanGenerator(db, r).generate()));

    // 비교쌍 목록 파일로 부분 평가. 자기 자신과의 비교는 거부(PlanError)
    writeTextFile(dir / "pairs.csv", "101_1,101_2\n101_1,102_3\n");
    const Plan p = PlanFile::load(db, dir / "pairs.csv");
    CHECK(p.comparisons.size() == 2 && p.genuineCount() == 1);

    // seed 줄이 없는 비교쌍 목록은 파일 순서(정렬된 순서)대로 실행하지 않고 seed로 섞는다. 같은 seed면 같은 순서.
    std::vector<Comparison> sortedPairs = all.comparisons;
    std::sort(sortedPairs.begin(), sortedPairs.end(),
              [](const Comparison& x, const Comparison& y) { return x.enroll != y.enroll ? x.enroll < y.enroll : x.probe < y.probe; });
    std::string sortedText;
    for (const Comparison& pair : sortedPairs) sortedText += db.sample(pair.enroll).id + "," + db.sample(pair.probe).id + "\n";
    writeTextFile(dir / "sorted.csv", sortedText);
    const Plan x = PlanFile::load(db, dir / "sorted.csv", false, 7), y = PlanFile::load(db, dir / "sorted.csv", false, 7);
    CHECK(x.comparisons.size() == sortedPairs.size() && x.seed == 7);
    CHECK(sameOrder(x, y));
    bool fileOrder = true;
    for (size_t i = 0; i < sortedPairs.size(); ++i)
        fileOrder = fileOrder && x.comparisons[i].enroll == sortedPairs[i].enroll && x.comparisons[i].probe == sortedPairs[i].probe;
    CHECK(!fileOrder);
    CHECK(!sameOrder(x, PlanFile::load(db, dir / "sorted.csv", false, 8)));
    // 섞은 계획을 저장하면 seed 줄이 생기므로, 다시 불러올 때는 다른 seed를 줘도 순서가 그대로 재현된다
    PlanFile::save(x, db, dir / "shuffled.csv");
    CHECK(sameOrder(x, PlanFile::load(db, dir / "shuffled.csv", false, 99)));
    writeTextFile(dir / "self.csv", "enroll,probe\n101_1,101_1\n");
    CHECK_THROWS(PlanFile::load(db, dir / "self.csv"), PlanError);
    writeTextFile(dir / "unknown.csv", "enroll,probe\n101_1,999_9\n");
    CHECK_THROWS(PlanFile::load(db, dir / "unknown.csv"), PlanError);
    CHECK_THROWS(PlanFile::load(db, dir / "missing.csv"), EvalError);  // 기반 클래스로도 잡힌다

    // 실행 순번 범위로 부분 평가: 5..10번 비교만, 템플릿도 필요한 것만
    const Plan s = all.slice(5, 10, db.samples().size());
    CHECK(s.comparisons.size() == 6);
    bool same = true;
    for (size_t i = 0; i < 6; ++i)
        same = same && s.comparisons[i].enroll == all.comparisons[i + 4].enroll && s.comparisons[i].probe == all.comparisons[i + 4].probe;
    CHECK(same);
    CHECK(s.enrollSamples.size() <= 6 && s.probeSamples.size() <= 6);
    CHECK(all.slice(1, 1000000, db.samples().size()).comparisons.size() == all.comparisons.size());

    // 내용이 같은 영상은 이름이 달라도 비교하지 않는다
    writeTextFile(dir / "101_1.raw", "x");
    writeTextFile(dir / "102_1.raw", "x");
    db.scan(dir, NamingScheme::Auto);
    CHECK(db.computeContentHashes() == 1);
    const Plan noTwins = PlanGenerator(db, PlanRules::preset(PlanRules::Preset::AllPairs)).generate();
    CHECK(noTwins.excludedIdentical == 2);  // (101_1, 102_1) 과 (102_1, 101_1)
    CHECK(noTwins.comparisons.size() == all.comparisons.size() - 2);
    fs::remove_all(dir);
}

void testSelectionRules() {
    const fs::path dir = makeTestDatabase();
    Database db;
    db.scan(dir, NamingScheme::Auto);
    Rng rng(1);
    const std::vector<int>& first = db.samplesOf("101");

    PlanRules r;
    r.enroll = PlanRules::Enroll::Indices;
    r.enrollIndices = {2, 3};
    CHECK(EnrollRule::create(r)->select(db, first, rng).size() == 2);
    r.enroll = PlanRules::Enroll::FirstPerSubject;
    const std::vector<int> picked = EnrollRule::create(r)->select(db, first, rng);
    CHECK(picked.size() == 1 && db.sample(picked[0]).index == 1);

    // 지정 순번(2번)끼리만 타인 비교: 2번 영상은 다른 손가락 3개의 2번 영상과, 1번 영상은 아무것도 없음
    r.impostor = PlanRules::Impostor::SelectedIndex;
    r.impostorIndex = 2;
    std::unique_ptr<ImpostorRule> impostor = ImpostorRule::create(r);
    CHECK(impostor->select(db, first[1], rng).size() == 3);
    CHECK(impostor->select(db, first[0], rng).empty());
    // dynamic_cast로 실제 객체의 종류를 확인
    CHECK(dynamic_cast<ImpostorSelectedImpression*>(impostor.get()) != nullptr);
    r.impostor = PlanRules::Impostor::None;
    CHECK(dynamic_cast<ImpostorNone*>(ImpostorRule::create(r).get()) != nullptr);
    fs::remove_all(dir);
}

void testRng() {
    Rng a(42), b(42);
    bool same = true;
    for (int i = 0; i < 100; ++i) same = same && a.next() == b.next();
    CHECK(same);
    Rng c(7);
    for (int i = 0; i < 1000; ++i) CHECK(c.below(10) < 10);
    std::vector<int> items{1, 2, 3, 4, 5, 6, 7, 8};
    c.keepRandom(items, 3);
    CHECK(items.size() == 3 && std::is_sorted(items.begin(), items.end()));
}

// ================================================================== 파일 형식과 도구 클래스
void testCsv() {
    CsvLine line;
    line << "plain" << "a,b" << "say \"hi\"" << 42 << 'G';
    CHECK(line.str() == "plain,\"a,b\",\"say \"\"hi\"\"\",42,G");
    const std::vector<std::string> fields = csvSplit(line.str());
    CHECK(fields.size() == 5 && fields[1] == "a,b" && fields[2] == "say \"hi\"");

    const fs::path file = fs::temp_directory_path() / "fpeval_test.csv";
    writeTextFile(file, "\xEF\xBB\xBFname,score\nA,0.5\n\nB,0.25\n");
    const std::vector<CsvRow> rows = readCsvTable(file);
    CHECK(rows.size() == 2);
    CHECK(rows[0]["name"] == "A" && rows[1]["name"] == "B");  // operator[] 로 열 이름 접근
    NEAR(rows[1].number("score"), 0.25);
    CHECK(rows[0]["missing"].empty());
    fs::remove(file);
}

void testIniFile() {
    IniFile ini;
    ini["state"] = "finished";
    ini["workers"] = "4";
    ini["state"] = "cancelled";  // 같은 키는 덮어쓴다
    const fs::path file = fs::temp_directory_path() / "fpeval_test.ini";
    ini.save(file, "test");
    const IniFile loaded = IniFile::load(file);
    CHECK(loaded["state"] == "cancelled" && loaded["workers"] == "4" && loaded["nothing"].empty());
    fs::remove(file);
    CHECK_THROWS(IniFile::load(file), FileError);
}

void testAccumulator() {
    Accumulator<int> sizes;
    CHECK(sizes.count() == 0 && sizes.mean() == 0 && sizes.max() == 0);
    sizes += 10;
    sizes += 30;
    CHECK(sizes.count() == 2 && sizes.max() == 30);
    NEAR(sizes.mean(), 20.0);
    Accumulator<double> times;
    times += 1.5;
    NEAR(times.mean(), 1.5);
}

void testSha256() {
    CHECK(Sha256::ofData("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Sha256::ofData("", 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

void testProtocol() {
    proto::MessageWriter w;
    const uint8_t blob[3] = {1, 2, 3};
    w << static_cast<int32_t>(-5) << 0.125 << std::string("hello") << proto::ByteView{blob, 3} << static_cast<uint32_t>(7);
    proto::MessageReader r(w.bytes().data(), w.bytes().size());
    int32_t i = 0;
    double d = 0;
    std::string s;
    proto::ByteView v;
    uint32_t u = 0;
    r >> i >> d >> s >> v >> u;
    CHECK(static_cast<bool>(r) && i == -5 && d == 0.125 && s == "hello" && v.size == 3 && v.data[2] == 3 && u == 7);
    proto::MessageReader truncated(w.bytes().data(), 6);  // 내용이 모자라면 실패 상태
    truncated >> i >> d;
    CHECK(!truncated);
}

// 점수 자릿수 검사: float로 계산한 셋째 자리 점수(수업 예제 DLL의 0.8f)는 허용, 넷째 자리 값은 거부
void testScoreDecimals() {
    const double sampleDllScore = 0.8f;  // 0.800000011920929
    CHECK(sampleDllScore != 0.8);
    CHECK(!proto::hasExtraDecimals(sampleDllScore));
    CHECK(proto::roundScoreTo3(sampleDllScore) == 0.8);
    CHECK(!proto::hasExtraDecimals(static_cast<double>(0.123f)));
    CHECK(!proto::hasExtraDecimals(0.0) && !proto::hasExtraDecimals(1.0) && !proto::hasExtraDecimals(0.437));
    CHECK(proto::hasExtraDecimals(0.8004));
    CHECK(proto::hasExtraDecimals(0.1235));
    CHECK(proto::hasExtraDecimals(0.80001));
}

void testCallStatus() {
    for (CallStatus s : {CallStatus::Ok, CallStatus::Timeout, CallStatus::Crash, CallStatus::Mismatch})
        CHECK(callStatusFromString(toString(s)) == s);
    std::ostringstream out;
    out << CallStatus::Timeout;  // operator<< 오버로딩
    CHECK(out.str() == "TIMEOUT");
    CHECK(attemptOutcomeFromCode(toCode(AttemptOutcome::ProbeFailure)) == AttemptOutcome::ProbeFailure);
}

void testImages() {
    CHECK(dynamic_cast<TiffReader*>(ImageReader::create(".tif", 0, 0).get()) != nullptr);
    CHECK(dynamic_cast<RawReader*>(ImageReader::create(".raw", 300, 300).get()) != nullptr);
    CHECK(ImageReader::create(".jpg", 0, 0) == nullptr);
    CHECK_THROWS(loadImage(fs::temp_directory_path() / "no_such_image.tif"), ImageError);

    const fs::path raw = fs::temp_directory_path() / "fpeval_test.raw";
    writeTextFile(raw, std::string(6, '\x80'));
    const GrayImage image = loadImage(raw, 3, 2);
    CHECK(image.width == 3 && image.height == 2 && image.pixels[5] == 0x80);
    CHECK_THROWS(loadImage(raw, 4, 4), ImageError);  // 크기가 맞지 않음
    CHECK_THROWS(loadImage(raw), ImageError);        // RAW는 센서 크기가 필요
    fs::remove(raw);

    CHECK(SensorProfile::find(2) && SensorProfile::find(2)->width == 300);
    CHECK(SensorProfile::find(4) == nullptr);
    CHECK(SensorProfile::findBySize(640, 480)->iType == 3);
}

// 같은 화소를 BMP / PGM / RAW 로 저장해도 같은 영상으로 찾아야 한다 (파일 내용은 서로 다름)
void testDuplicateAcrossFormats() {
    const int w = 5, h = 3;
    std::vector<uint8_t> pixels(w * h);
    for (int i = 0; i < w * h; ++i) pixels[i] = static_cast<uint8_t>(i * 17);

    std::string pgm = "P5\n5 3\n255\n";
    pgm.append(pixels.begin(), pixels.end());

    // 8비트 BMP: 머리말 54 + 색상표 1024 + 아래 줄부터, 한 줄을 4바이트 단위로 채움
    const int stride = (w + 3) / 4 * 4;
    const uint32_t dataOffset = 54 + 1024, fileSize = dataOffset + stride * h;
    std::vector<uint8_t> bmp(fileSize, 0);
    auto put32 = [&](size_t at, uint32_t v) { for (int k = 0; k < 4; ++k) bmp[at + k] = static_cast<uint8_t>(v >> (8 * k)); };
    bmp[0] = 'B', bmp[1] = 'M';
    put32(2, fileSize), put32(10, dataOffset), put32(14, 40), put32(18, w), put32(22, h);
    bmp[26] = 1, bmp[28] = 8;  // 면 1개, 8비트
    put32(46, 256);
    for (int i = 0; i < 256; ++i) bmp[54 + 4 * i] = bmp[55 + 4 * i] = bmp[56 + 4 * i] = static_cast<uint8_t>(i);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) bmp[dataOffset + (h - 1 - y) * stride + x] = pixels[y * w + x];

    const fs::path dir = fs::temp_directory_path() / "fpeval_test_formats";
    std::error_code ec;
    fs::remove_all(dir, ec);
    writeFile(dir / "101_1.bmp", bmp.data(), bmp.size());
    writeTextFile(dir / "101_2.pgm", pgm);
    writeFile(dir / "102_1.raw", pixels.data(), pixels.size());
    pixels[0] ^= 1;  // 화소 하나만 다른 영상
    writeFile(dir / "102_2.raw", pixels.data(), pixels.size());

    Database db;
    db.scan(dir, NamingScheme::Auto);
    CHECK(db.computeContentHashes() == 2);  // 101_2, 102_1 이 101_1 과 같다
    const int bmpSample = db.findSample("101_1"), pgmSample = db.findSample("101_2");
    const int rawSample = db.findSample("102_1"), otherSample = db.findSample("102_2");
    CHECK(db.sameContent(bmpSample, pgmSample) && db.sameContent(bmpSample, rawSample));
    CHECK(!db.sameContent(rawSample, otherSample));
    CHECK(db.duplicateGroups().size() == 1 && db.duplicateGroups().front().size() == 3);
    fs::remove_all(dir);
}

void testDatabaseErrors() {
    CHECK_THROWS(Database().scan(fs::temp_directory_path() / "fpeval_no_such_folder", NamingScheme::Auto), DatabaseError);
    const fs::path empty = fs::temp_directory_path() / "fpeval_empty_db";
    fs::create_directories(empty);
    CHECK_THROWS(Database().scan(empty, NamingScheme::Auto), EvalError);
    fs::remove_all(empty);
}

void testCharts() {
    const Metrics m = MetricsCalculator().compute(attempts({0.9, 0.8, 0.4}, {0.1, 0.2, 0.5}), counts(6, 0, 6, 0));
    ChartStyle style;
    style.subtitle = "test";
    for (ChartKind kind : {ChartKind::Det, ChartKind::ScoreDistribution, ChartKind::ErrorRates, ChartKind::Roc}) {
        const std::unique_ptr<Chart> chart = Chart::create(kind, m, style);
        const std::string svg = chart->toSvg();
        CHECK(svg.rfind("<?xml", 0) == 0 && svg.find("</svg>") != std::string::npos && svg.find(" - test") != std::string::npos);
        const std::vector<uint8_t> pdf = chart->toPdf();
        CHECK(pdf.size() > 100 && pdf[0] == '%' && pdf[1] == 'P');
    }
    CHECK(std::string(Chart::create(ChartKind::Det, m, style)->fileStem()) == "det_curve");
    // 흑백 인쇄에서도 구분되도록 FNMR(t)는 점선, 본인/타인 색은 파랑/주황
    const std::string rates = Chart::create(ChartKind::ErrorRates, m, style)->toSvg();
    CHECK(rates.find("stroke-dasharray=\"7 4\"") != std::string::npos);
    CHECK(rates.find("#2a7fc1") != std::string::npos && rates.find("#d95f02") != std::string::npos);
    // 점수 분포 눈금: 0에서 "-0.0"이 나오지 않고, 세로축은 1·2·5 단위 (여기서는 막대 최고 1/3 → 10 % 간격)
    const std::string distribution = Chart::create(ChartKind::ScoreDistribution, m, style)->toSvg();
    CHECK(distribution.find("-0.0") == std::string::npos);
    CHECK(distribution.find(">10%<") != std::string::npos && distribution.find(">40%<") != std::string::npos);
    // FMR = 0인 점은 로그 축 끝에 붙여 그리지 않고 ZeroFMR 표시로 보여 준다
    CHECK(Chart::create(ChartKind::Det, m, style)->toSvg().find("ZeroFMR") != std::string::npos);
}

// 화면·리포트용 한국어 번역: 로그 원문(영어)을 바꾸지 않고 보여 줄 때만 번역한다
void testMessages() {
    const KoreanMessageTranslator& ko = KoreanMessageTranslator::instance();
    const MessageTranslator& base = ko;  // [다형성] 기반 클래스 참조로 불러도 같은 결과
    CHECK(base.translate("no result within 3000 ms; process killed") == "3000 ms 안에 결과가 없어 프로세스를 강제 종료");
    CHECK(ko.translate("no enrollment template (CRASH)") == "등록 템플릿 없음 (충돌)");
    CHECK(ko.translate("KISA_Enroll(102_2) CRASH: access violation (write at 0000000000000000)") ==
          "KISA_Enroll(102_2) 충돌: 접근 위반 (주소 0000000000000000에 쓰기)");
    CHECK(ko.translate("process terminated: stack overflow (0xC00000FD)") == "프로세스 비정상 종료: 스택 넘침 (0xC00000FD)");
    CHECK(ko.translate("worker 3 restarted") == "프로세스 3 다시 시작");
    CHECK(ko.translate("80 images, 10 subjects x 8 impressions") == "영상 80장 (손가락 10개 × 8장)");
    CHECK(ko.translate("enroll=all; genuine=all-unordered; impostor=first-sample, symmetric; order=shuffled; seed=7") ==
          "등록=전체; 본인 비교=중복 제외 전체(i<j); 타인 비교=첫 영상끼리, 대칭 중복 제외; 순서=무작위; 시드=7");
    CHECK(ko.translate("plan pair list; order=shuffled; seed=5 -> 7 genuine, 5 impostor comparisons") ==
          "시험 계획 비교쌍 목록; 순서=무작위; 시드=5 → 본인 비교 7회, 타인 비교 5회");
    CHECK(ko.translate("loaded run run_20261205_101010") == "평가 결과 폴더에서 불러옴: run_20261205_101010");
    CHECK(ko.translate("<subject>_<index>") == "<손가락>_<순번>" && ko.translate("generated") == "규칙으로 생성");
    CHECK(ko.translate("not a folder: C:\\db") == "폴더가 아님: C:\\db");
    CHECK(ko.translate("score 0.80041 has more than 3 decimals (treated as comparison rejection)") ==
          "점수 0.80041: 소수 넷째 자리 이상 (비교 거부로 처리)");
    CHECK(ko.translate("something the table does not know") == "something the table does not know");  // 규칙에 없으면 원문
    CHECK(ko.translate("").empty());
    CHECK(ko.translate("TIMEOUT") == "시간 초과" && ko.translate("dummy_crash.dll") == "dummy_crash.dll");  // 소문자 파일 이름은 그대로
    CHECK(std::string(toKorean(CallStatus::Mismatch)) == "출력 불일치");
}

void testZip() {
    CHECK(crc32("123456789", 9) == 0xCBF43926u);  // 표준 확인 값
    ZipWriter zip;
    zip.add("a.txt", std::string("hello"));
    const std::vector<uint8_t> bytes = zip.finish();
    CHECK(bytes.size() > 30 && bytes[0] == 'P' && bytes[1] == 'K');
}
}  // namespace

int main() {
    testPerfectSeparation();
    testExactCrossing();
    testFvcEstimate();
    testEerEstimatorPolymorphism();
    testFailures();
    testAllEnrollFailed();
    testFmr100();
    testFvcFirstBranch();
    testFmr1000();
    testTextMarkup();
    testStatusCounts();
    testPlanRules();
    testSelectionRules();
    testRng();
    testCsv();
    testIniFile();
    testAccumulator();
    testSha256();
    testProtocol();
    testScoreDecimals();
    testCallStatus();
    testImages();
    testDuplicateAcrossFormats();
    testDatabaseErrors();
    testCharts();
    testZip();
    testMessages();
    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}

#include "eval/ReportBuilder.h"

#include <cmath>

#include "eval/EerEstimator.h"
#include "eval/Image.h"
#include "eval/RunStats.h"
#include "eval/StatusCounts.h"

namespace fpe {

namespace {
// 표에 넣을 값 표기
std::string percent(double v, int decimals = 3) { return std::isnan(v) ? "N/A" : formatDouble(100.0 * v, decimals) + " %"; }
std::string thresholdText(double t) { return std::isnan(t) ? "-" : "t = " + formatDouble(t, 4); }
std::string ratio(size_t a, size_t b) { return std::to_string(a) + " / " + std::to_string(b); }
std::string milliseconds(double v) { return formatDouble(v, 2) + " ms"; }
std::string byteSize(double v) {
    if (v >= 1024 * 1024) return formatDouble(v / (1024.0 * 1024.0), 2) + " MB";
    if (v >= 1024) return formatDouble(v / 1024.0, 1) + " KB";
    return formatDouble(v, 0) + " B";
}
// "등록 실패 3 / 70" 뒤에 원인을 붙인다: "(실패 반환 2, 시간 초과 1)"
std::string withCauses(const std::string& text, const std::string& causes) { return causes.empty() ? text : text + " (" + causes + ")"; }

// K-NBTC 기준 (안내서): 시험이 유효하려면 FTE, FTA < 5 %, 인증 기준은 EER <= 1 %
bool validTest(const Metrics& m) { return m.fte < 0.05 && m.fta < 0.05; }
bool passesEer(const Metrics& m) { return !std::isnan(m.eer.eer) && m.eer.eer <= 0.01; }
}  // namespace

ReportBuilder::ReportBuilder(const Database& db, const Plan& plan, const RunResult& run, const Metrics& metrics,
                             const MessageTranslator& translator)
    : m_db(db), m_plan(plan), m_run(run), m_metrics(metrics), m_translator(translator) {}

ReportDocument ReportBuilder::build(const ReportOptions& o) const {
    ReportDocument doc;
    doc.addTitle(o.title);
    doc.addParagraph("알고리즘 " + toUtf8(m_run.config.dll.filename()) + "  |  테스트 DB " + toUtf8(m_db.root().filename()) +
                     "  |  평가 ID " + toUtf8(m_run.runDir.filename()) + "  |  생성 " + nowIso() +
                     (m_run.cancelled ? "  |  [중단된 평가: 완료된 비교만 집계]" : ""));
    addSummary(doc);
    if (o.items.overview) addOverview(doc);
    addResults(doc, o.items);
    addCharts(doc, o.items);
    if (o.items.failures) addFailures(doc, o.maxFailureRows);
    if (o.items.formulas) addFormulas(doc);
    return doc;
}

// 첫 쪽 요약: 발표나 인쇄에서 한눈에 보이는 숫자 여섯 개 (GUI 결과 화면의 타일과 같은 내용)
void ReportBuilder::addSummary(ReportDocument& doc) const {
    const Metrics& m = m_metrics;
    const StatusCounts counts = StatusCounts::from(m_plan, m_run);
    auto operatingNote = [](const OperatingPoint& p) { return p.defined() ? "임계값 " + formatDouble(p.threshold, 3) : std::string("도달 불가"); };
    const bool valid = validTest(m), pass = passesEer(m);
    const bool fewImpostors = m.nI < 1000;  // FMR1000은 타인 비교가 1000회 이상이어야 의미가 있다
    const std::string causes = counts.describe();

    doc.addSummary({
        {"EER", percent(m.eer.eer), EerEstimator::create(m_run.config.metricOptions.eerMethod)->name(), "accent"},
        {"FMR100", percent(m.fmr100.value), operatingNote(m.fmr100), ""},
        {"FMR1000", percent(m.fmr1000.value), fewImpostors ? "타인 비교 " + std::to_string(m.nI) + "회 (1,000회 미만)" : operatingNote(m.fmr1000),
         fewImpostors ? "warning" : ""},
        {"FTE · FTA", percent(m.fte, 2) + " · " + percent(m.fta, 2), valid ? "둘 다 5 % 미만 (시험 유효)" : "5 % 이상: 시험 무효",
         valid ? "" : "error"},
        {"호출 오류", counts.problems() ? std::to_string(counts.problems()) + "건" : "없음",
         causes.empty() ? "호출 " + std::to_string(counts.calls()) + "회 모두 성공" : causes,
         counts.problems() ? "error" : causes.empty() ? "ok" : "warning"},
        {"K-NBTC 인증 기준", !valid ? "결과 무효" : pass ? "통과" : "미달", "EER ≤ 1 % (FTE·FTA < 5 %)", !valid ? "error" : pass ? "ok" : "warning"},
    });
}

Table ReportBuilder::resultTable(const ReportItems& it) const {
    const Metrics& m = m_metrics;
    const RunStats st = RunStats::from(m_plan, m_run);
    const StatusCounts counts = StatusCounts::from(m_plan, m_run);
    using Function = StatusCounts::Function;
    Table t{{"평가 항목", "결과", "비고"}};
    if (it.fte) t.push_back({"FTE", percent(m.fte), withCauses("등록 실패 " + ratio(m.nEnrollFail, m.nEnroll), counts.describe(Function::Enroll))});
    if (it.fta)
        t.push_back({"FTA", percent(m.fta), withCauses("인식 템플릿 실패 " + ratio(m.nProbeFail, m.nProbe), counts.describe(Function::Attempt))});
    if (it.rej) {
        t.push_back({"REJ_{genuine}", percent(m.rejGenuine), "N_{G,MF} / N_{G,attempted} = " + ratio(m.nGAttempted - m.nGOk, m.nGAttempted)});
        t.push_back({"REJ_{impostor}", percent(m.rejImpostor), "N_{I,MF} / N_{I,attempted} = " + ratio(m.nIAttempted - m.nIOk, m.nIAttempted)});
    }
    if (it.eer)
        t.push_back({"EER", percent(m.eer.eer),
                     m.eer.exact ? "FMR(t) = FNMR(t), " + thresholdText(m.eer.t1)
                                 : "[" + percent(m.eer.low) + ", " + percent(m.eer.high) + "], t_{1} = " + formatDouble(m.eer.t1, 4) +
                                       ", t_{2} = " + formatDouble(m.eer.t2, 4)});
    if (it.eerStar) t.push_back({"EER*", percent(m.eerStar.eer), "성공한 비교만 사용 (실패가 없으면 EER과 같음)"});
    if (it.zeroFmr) t.push_back({"ZeroFMR", percent(m.zeroFmr.value), "FMR = 0 %에서 최저 FNMR, " + thresholdText(m.zeroFmr.threshold)});
    if (it.zeroFnmr)
        t.push_back({"ZeroFNMR", percent(m.zeroFnmr.value),
                     m.zeroFnmr.defined() ? "FNMR = 0 %에서 최저 FMR, " + thresholdText(m.zeroFnmr.threshold)
                                          : "FNMR = 0 %에 도달하는 임계값 없음 (실패 또는 0점 본인 비교 존재)"});
    if (it.fmr100) t.push_back({"FMR100", percent(m.fmr100.value), "FMR ≤ 1 %에서 최저 FNMR, " + thresholdText(m.fmr100.threshold)});
    if (it.fmr1000)
        t.push_back({"FMR1000", percent(m.fmr1000.value),
                     "FMR ≤ 0.1 %에서 최저 FNMR, " + thresholdText(m.fmr1000.threshold) +
                         (m.nI < 1000 ? " (타인 비교 " + std::to_string(m.nI) + "회: 0.1 %를 구분하기에 부족)" : "")});
    if (it.enrollTime) {
        t.push_back({"평균 등록 시간", milliseconds(st.enrollMs.mean()),
                     "KISA_Enroll " + std::to_string(st.enrollMs.count()) + "회, 최대 " + milliseconds(st.enrollMs.max())});
        t.push_back({"평균 인식 템플릿 추출 시간", milliseconds(st.attemptMs.mean()),
                     "KISA_Attempt " + std::to_string(st.attemptMs.count()) + "회, 최대 " + milliseconds(st.attemptMs.max())});
    }
    if (it.matchTime) {
        t.push_back({"평균 매칭 시간 (전체)", milliseconds(st.matchMs.mean()),
                     "KISA_Compare " + std::to_string(st.matchMs.count()) + "회, 최대 " + milliseconds(st.matchMs.max())});
        t.push_back({"평균 매칭 시간 (본인)", milliseconds(st.matchGenuineMs.mean()), ""});
        t.push_back({"평균 매칭 시간 (타인)", milliseconds(st.matchImpostorMs.mean()), ""});
    }
    if (it.templateSize) {
        t.push_back({"등록 템플릿 크기", byteSize(st.enrollSize.mean()) + " (평균)", "최대 " + byteSize(st.enrollSize.max())});
        t.push_back({"인식 템플릿 크기", byteSize(st.attemptSize.mean()) + " (평균)", "최대 " + byteSize(st.attemptSize.max())});
    }
    return t;
}

void ReportBuilder::addOverview(ReportDocument& doc) const {
    const RunConfig& cfg = m_run.config;
    const SensorProfile* sensor = SensorProfile::find(cfg.iType);
    std::error_code ec;
    const auto dllSize = fs::exists(cfg.dll, ec) ? fs::file_size(cfg.dll, ec) : 0;
    const std::string sensorText = std::to_string(cfg.iType) + (sensor ? std::string(": ") + sensor->name + " (" + std::to_string(sensor->width) +
                                                                             " × " + std::to_string(sensor->height) + ") — " +
                                                                             translate(sensor->description)
                                                                       : std::string());
    const std::string formulaText =
        "EER: " + EerEstimator::create(cfg.metricOptions.eerMethod)->name() + ", 인식 템플릿 실패: " +
        (cfg.metricOptions.probeFailure == MetricOptions::ProbeFailure::AsEnrollFailure ? "N_{EF}로 집계" : "N_{MF}로 집계");

    doc.addHeading1("1. 평가 개요");
    doc.addTable({{"구분", "내용"},
                  {"알고리즘 파일", toUtf8(cfg.dll.filename())},
                  {"경로", toUtf8(cfg.dll)},
                  {"크기 / SHA-256", byteSize(double(dllSize)) + " / " + m_run.dllSha256},
                  {"구조", std::to_string(m_run.dllBits) + "비트 DLL (" + translate(m_run.hostInfo) + ")"},
                  {"테스트 DB", toUtf8(m_db.root())},
                  {"DB 구성", translate(m_db.summary()) + " (파일명 규칙: " + translate(m_db.schemeName()) + ")"},
                  {"센서 (iType)", sensorText},
                  {"시험 규칙", translate(m_plan.rulesText)},
                  {"규칙 출처", translate(m_plan.source) + " (시드 " + std::to_string(m_plan.seed) + ")"},
                  {"시험 규모", "등록 " + std::to_string(m_plan.enrollSamples.size()) + " + 인식 " + std::to_string(m_plan.probeSamples.size()) +
                                    " 템플릿, 본인 비교 " + std::to_string(m_plan.genuineCount()) + "회, 타인 비교 " +
                                    std::to_string(m_plan.impostorCount()) + "회"},
                  {"병렬 실행 / 제한 시간", std::to_string(cfg.workers) + "개 프로세스 / 템플릿 추출 " + std::to_string(cfg.extractTimeoutMs) +
                                                " ms, 비교 " + std::to_string(cfg.compareTimeoutMs) + " ms"},
                  {"점수 처리", toString(cfg.scorePolicy)},
                  {"적용 수식", formulaText},
                  {"수행 시간", m_run.startedAt + " ~ " + m_run.finishedAt + " (" + formatDouble(m_run.elapsedSec, 1) + "초, 프로세스 재시작 " +
                                    std::to_string(m_run.workerRestarts) + "회)"},
                  {"생성물 폴더", toUtf8(m_run.runDir) + " (템플릿: " + toUtf8(m_run.templateDir) + ")"}});
}

void ReportBuilder::addResults(ReportDocument& doc, const ReportItems& items) const {
    const Metrics& m = m_metrics;
    doc.addHeading1("2. 성능 평가 결과");
    doc.addTable(resultTable(items));
    doc.addNote("시간은 알고리즘 함수 호출 구간만 측정한 값입니다 (프로세스 간 통신 제외).");

    if (items.verdict) {
        doc.addHeading2("K-NBTC 인증 기준 대비");
        const bool valid = validTest(m), pass = passesEer(m);
        doc.addTable({{"기준", "값", "판정"},
                      {"시험 유효성: FTE, FTA < 5 %", percent(m.fte) + ", " + percent(m.fta), valid ? "통과" : "결과 무효"},
                      {"지문인식 인증 기준: EER ≤ 1 %", percent(m.eer.eer), pass ? "통과" : "미달"}});
        doc.addNote("기준 출처: KISA 안내서(2025년 11월) 15~16쪽. FTE나 FTA가 5 % 이상이면 EER과 관계없이 시험 결과가 무효입니다.");
    }
    if (items.counts) {
        doc.addHeading2("시도 횟수");
        doc.addTable({{"구분", "사전 정의 시도 (N)", "등록·템플릿 실패 (N_{EF})", "매칭 실패 (N_{MF})", "매칭 수행", "성공"},
                      {"본인 (Genuine)", std::to_string(m.nG), std::to_string(m.nGEF), std::to_string(m.nGMF),
                       std::to_string(m.nGAttempted), std::to_string(m.nGOk)},
                      {"타인 (Impostor)", std::to_string(m.nI), std::to_string(m.nIEF), std::to_string(m.nIMF),
                       std::to_string(m.nIAttempted), std::to_string(m.nIOk)}});
    }
}

void ReportBuilder::addCharts(ReportDocument& doc, const ReportItems& it) const {
    if (!(it.det || it.distribution || it.errorRates || it.roc)) return;
    doc.addHeading1("3. 성능 그래프");
    if (it.det) doc.addChart(ChartKind::Det, "그림 1. DET 곡선 (FMR100 · FMR1000 · FMR10000 표시)");
    if (it.distribution) doc.addChart(ChartKind::ScoreDistribution, "그림 2. 본인 · 타인 점수 분포");
    if (it.errorRates) doc.addChart(ChartKind::ErrorRates, "그림 3. 임계값에 따른 FMR(t) · FNMR(t)");
    if (it.roc) doc.addChart(ChartKind::Roc, "그림 4. ROC 곡선 (FMR 대비 본인 수락률)");
    doc.addNote("그래프는 report/figures 폴더에 SVG, PDF, EMF 벡터 형식으로 따로 저장됩니다.");
}

void ReportBuilder::addFailures(ReportDocument& doc, size_t maxRows) const {
    doc.addHeading1("4. 오류 및 이상 동작");

    // 상태별 호출 수 (성공 → 심각한 상태 순서). 칸에는 한국어 이름과 로그 파일의 코드를 함께 적는다.
    const StatusCounts counts = StatusCounts::from(m_plan, m_run);
    using Function = StatusCounts::Function;
    Table summary{{"상태", "KISA_Enroll", "KISA_Attempt", "KISA_Compare"}};
    auto addStatus = [&](CallStatus status) {
        if (counts.total(status) == 0) return;
        summary.push_back({std::string(toKorean(status)) + " (" + toString(status) + ")", std::to_string(counts.count(Function::Enroll, status)),
                           std::to_string(counts.count(Function::Attempt, status)), std::to_string(counts.count(Function::Compare, status))});
    };
    addStatus(CallStatus::Ok);
    for (CallStatus status : StatusCounts::severityOrder()) addStatus(status);
    doc.addTable(summary);
    doc.addNote("실패 반환: 함수가 실패를 반환 / 시간 초과: 제한 시간을 넘겨 프로세스를 강제 종료 / 충돌: 예외 또는 프로세스 비정상 종료 / "
                "출력 불일치: 성공을 반환했지만 출력이 규격과 다름 / 영상 읽기 실패: 평가 프로그램이 영상을 읽지 못함 / "
                "미수행: 필요한 템플릿이 없어 실행하지 않음 / 호스트 오류: 평가 프로그램 쪽 문제");

    // 실패한 호출 목록 (최대 maxRows 줄)
    Table list{{"함수", "대상", "상태", "반환값", "오류 코드", "알고리즘 메시지", "평가 프로그램 판단"}};
    size_t total = 0;
    auto addRow = [&](const std::string& function, const std::string& target, const CallRecord& r) {
        if (total++ < maxRows)
            list.push_back({function, target, toKorean(r.status), std::to_string(r.ret), std::to_string(r.errorCode), r.message, translate(r.detail)});
    };
    for (int s : m_plan.enrollSamples)
        if (m_run.enrolls[s].done && !m_run.enrolls[s].ok()) addRow("KISA_Enroll", m_db.sample(s).id, m_run.enrolls[s]);
    for (int s : m_plan.probeSamples)
        if (m_run.attempts[s].done && !m_run.attempts[s].ok()) addRow("KISA_Attempt", m_db.sample(s).id, m_run.attempts[s]);
    for (size_t i = 0; i < m_run.compares.size(); ++i) {
        const CompareRecord& r = m_run.compares[i];
        if (!r.done || r.ok() || r.status == CallStatus::Skipped) continue;
        const Comparison& c = m_plan.comparisons[i];
        addRow("KISA_Compare", m_db.sample(c.enroll).id + " vs " + m_db.sample(c.probe).id + (c.genuine ? " (본인)" : " (타인)"), r);
    }
    if (total == 0) {
        doc.addParagraph("실패하거나 이상 동작한 호출이 없습니다.");
        return;
    }
    doc.addTable(list);
    if (total > maxRows)
        doc.addNote("전체 " + std::to_string(total) + "건 중 " + std::to_string(maxRows) +
                    "건만 표시. 전체 목록은 logs/extract.csv, logs/compare.csv 참고.");
}

void ReportBuilder::addFormulas(ReportDocument& doc) const {
    const MetricOptions& options = m_run.config.metricOptions;
    doc.addHeading1("부록. 적용 수식");
    doc.addTable(
        {{"항목", "정의"},
         {"이 리포트의 선택", "EER: " + EerEstimator::create(options.eerMethod)->name() + " / 인식 템플릿 실패: " +
                                (options.probeFailure == MetricOptions::ProbeFailure::AsEnrollFailure ? "N_{EF}로 집계 (등록 실패와 같게)"
                                                                                                      : "N_{MF}로 집계 (매칭 실패로)")},
         {"FTE", "N_{EF} / N_{Enroll} (등록 영상 읽기 실패, 실패 반환, 시간 초과, 충돌 포함)"},
         {"FTA", "인식용 영상에서 템플릿을 만들지 못한 비율 (KISA 안내서 정의)"},
         {"REJ_{genuine} / REJ_{impostor}", "N_{MF} / N_{attempted} (실제 수행한 매칭 중 실패 비율)"},
         {"FMR(t)", "N_{I, s≥t} / N_{I}  (N_{I}: 사전 정의된 전체 타인 시도 수)"},
         {"FNMR(t)", "(N_{G,EF} + N_{G,MF} + N_{G, s<t}) / N_{G}  (N_{G}: 사전 정의된 전체 본인 시도 수)"},
         {"EER", "t_{1} = max{t | FNMR(t) ≤ FMR(t)}, t_{2} = min{t | FNMR(t) ≥ FMR(t)}, EER = (EER_{low} + EER_{high}) / 2 "
                 "(FMR(t) = FNMR(t)인 t가 있으면 그 값)"},
         {"EER*", "FMR*(t) = card{ims ≥ t} / (NIRA − REJ_{NIRA}), FNMR*(t) = card{gms < t} / (NGRA − REJ_{NGRA})로 구한 EER"},
         {"ZeroFMR / ZeroFNMR", "FMR = 0 %에서 최저 FNMR / FNMR = 0 %에서 최저 FMR"},
         {"FMR100 / FMR1000", "FMR ≤ 1 % / FMR ≤ 0.1 %에서 최저 FNMR"},
         {"임계값 t", "관측된 모든 점수 (본인 ∪ 타인), 그래프는 모든 점수보다 큰 임계값 1개 추가"}});
}

}  // namespace fpe

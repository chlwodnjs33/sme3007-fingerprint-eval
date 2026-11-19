#include "eval/ReportBuilder.h"

#include <array>
#include <cmath>
#include <map>

#include "eval/EerEstimator.h"
#include "eval/Image.h"
#include "eval/RunStats.h"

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
}  // namespace

ReportBuilder::ReportBuilder(const Database& db, const Plan& plan, const RunResult& run, const Metrics& metrics)
    : m_db(db), m_plan(plan), m_run(run), m_metrics(metrics) {}

ReportDocument ReportBuilder::build(const ReportOptions& o) const {
    ReportDocument doc;
    doc.addTitle(o.title);
    doc.addParagraph("생성: " + nowIso() + "  |  평가 ID: " + toUtf8(m_run.runDir.filename()) +
                     (m_run.cancelled ? "  |  [중단된 평가: 완료된 비교만 집계]" : ""));
    if (o.items.overview) addOverview(doc);
    addResults(doc, o.items);
    addCharts(doc, o.items);
    if (o.items.failures) addFailures(doc, o.maxFailureRows);
    if (o.items.formulas) addFormulas(doc);
    return doc;
}

Table ReportBuilder::resultTable(const ReportItems& it) const {
    const Metrics& m = m_metrics;
    const RunStats st = RunStats::from(m_plan, m_run);
    Table t{{"평가 항목", "결과", "비고"}};
    if (it.fte) t.push_back({"FTE", percent(m.fte), "등록 실패 " + ratio(m.nEnrollFail, m.nEnroll)});
    if (it.fta) t.push_back({"FTA", percent(m.fta), "인식 템플릿 실패 " + ratio(m.nProbeFail, m.nProbe)});
    if (it.rej) {
        t.push_back({"REJ_genuine", percent(m.rejGenuine), "N_G,MF / N_G,match attempted = " + ratio(m.nGAttempted - m.nGOk, m.nGAttempted)});
        t.push_back({"REJ_impostor", percent(m.rejImpostor), "N_I,MF / N_I,match attempted = " + ratio(m.nIAttempted - m.nIOk, m.nIAttempted)});
    }
    if (it.eer)
        t.push_back({"EER", percent(m.eer.eer),
                     m.eer.exact ? "FMR(t) = FNMR(t) at " + thresholdText(m.eer.t1)
                                 : "[" + percent(m.eer.low) + ", " + percent(m.eer.high) + "], t1 = " + formatDouble(m.eer.t1, 4) +
                                       ", t2 = " + formatDouble(m.eer.t2, 4)});
    if (it.eerStar) t.push_back({"EER*", percent(m.eerStar.eer), "성공한 비교만 사용 (실패가 없으면 EER과 동일)"});
    if (it.zeroFmr) t.push_back({"ZeroFMR", percent(m.zeroFmr.value), "FMR = 0 % 에서 최저 FNMR, " + thresholdText(m.zeroFmr.threshold)});
    if (it.zeroFnmr)
        t.push_back({"ZeroFNMR", percent(m.zeroFnmr.value),
                     m.zeroFnmr.defined() ? "FNMR = 0 % 에서 최저 FMR, " + thresholdText(m.zeroFnmr.threshold)
                                          : "FNMR = 0 % 에 도달하는 임계값 없음 (실패 또는 0점 본인 비교 존재)"});
    if (it.fmr100) t.push_back({"FMR100", percent(m.fmr100.value), "FMR <= 1 % 에서 최저 FNMR, " + thresholdText(m.fmr100.threshold)});
    if (it.fmr1000) t.push_back({"FMR1000", percent(m.fmr1000.value), "FMR <= 0.1 % 에서 최저 FNMR, " + thresholdText(m.fmr1000.threshold)});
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
    const std::string sensorText = std::to_string(cfg.iType) + (sensor ? std::string(" - ") + sensor->name + ", " + std::to_string(sensor->width) +
                                                                             "x" + std::to_string(sensor->height)
                                                                       : std::string());
    const std::string formulaText =
        "EER: " + EerEstimator::create(cfg.metricOptions.eerMethod)->name() + ", 인식 템플릿 실패: " +
        (cfg.metricOptions.probeFailure == MetricOptions::ProbeFailure::AsEnrollFailure ? "N_EF로 집계" : "N_MF로 집계");

    doc.addHeading1("1. 평가 개요");
    doc.addTable({{"구분", "내용"},
                  {"알고리즘 파일", toUtf8(cfg.dll.filename())},
                  {"경로", toUtf8(cfg.dll)},
                  {"크기 / SHA-256", byteSize(double(dllSize)) + " / " + m_run.dllSha256},
                  {"구조", std::to_string(m_run.dllBits) + "-bit DLL (" + m_run.hostInfo + ")"},
                  {"테스트 DB", toUtf8(m_db.root())},
                  {"DB 구성", m_db.summary() + " (파일명 규칙: " + m_db.schemeName() + ")"},
                  {"센서 (iType)", sensorText},
                  {"시험 규칙", m_plan.rulesText},
                  {"규칙 출처", m_plan.source + " (seed " + std::to_string(m_plan.seed) + ")"},
                  {"시험 규모", std::to_string(m_plan.enrollSamples.size()) + " 등록 + " + std::to_string(m_plan.probeSamples.size()) +
                                    " 인식 템플릿, 본인 비교 " + std::to_string(m_plan.genuineCount()) + "회, 타인 비교 " +
                                    std::to_string(m_plan.impostorCount()) + "회"},
                  {"병렬 실행 / 제한 시간", std::to_string(cfg.workers) + "개 프로세스 / 추출 " + std::to_string(cfg.extractTimeoutMs) +
                                                " ms, 비교 " + std::to_string(cfg.compareTimeoutMs) + " ms"},
                  {"점수 처리", toString(cfg.scorePolicy)},
                  {"적용 수식", formulaText},
                  {"수행 시간", m_run.startedAt + " ~ " + m_run.finishedAt + " (" + formatDouble(m_run.elapsedSec, 1) +
                                    " s, 프로세스 재시작 " + std::to_string(m_run.workerRestarts) + "회)"},
                  {"생성물 폴더", toUtf8(m_run.runDir) + " (템플릿: " + toUtf8(m_run.templateDir) + ")"}});
}

void ReportBuilder::addResults(ReportDocument& doc, const ReportItems& items) const {
    const Metrics& m = m_metrics;
    doc.addHeading1("2. 성능 평가 결과");
    doc.addTable(resultTable(items));
    doc.addNote("시간은 알고리즘 함수 호출 구간만 측정한 값입니다 (프로세스 간 통신 제외).");

    if (items.verdict) {
        doc.addHeading2("K-NBTC 인증 기준 대비");
        const bool valid = m.fte < 0.05 && m.fta < 0.05;
        const bool pass = !std::isnan(m.eer.eer) && m.eer.eer <= 0.01;
        doc.addTable({{"기준", "값", "판정"},
                      {"시험 유효성: FTE, FTA < 5 %", percent(m.fte) + ", " + percent(m.fta), valid ? "PASS" : "FAIL (결과 무효)"},
                      {"지문인식 인증 기준: EER <= 1 %", percent(m.eer.eer), pass ? "PASS" : "FAIL"}});
    }
    if (items.counts) {
        doc.addHeading2("시도 횟수");
        doc.addTable({{"구분", "사전 정의 시도 (N)", "등록/템플릿 실패 (N_EF)", "매칭 실패 (N_MF)", "매칭 수행", "성공"},
                      {"본인 (Genuine)", std::to_string(m.nG), std::to_string(m.nGEF), std::to_string(m.nGMF),
                       std::to_string(m.nGAttempted), std::to_string(m.nGOk)},
                      {"타인 (Impostor)", std::to_string(m.nI), std::to_string(m.nIEF), std::to_string(m.nIMF),
                       std::to_string(m.nIAttempted), std::to_string(m.nIOk)}});
    }
}

void ReportBuilder::addCharts(ReportDocument& doc, const ReportItems& it) const {
    if (!(it.det || it.distribution || it.errorRates || it.roc)) return;
    doc.addHeading1("3. 성능 그래프");
    if (it.det) doc.addChart(ChartKind::Det, "그림 1. DET 곡선 (FMR100 / FMR1000 / FMR10000 표시)");
    if (it.distribution) doc.addChart(ChartKind::ScoreDistribution, "그림 2. 본인/타인 점수 분포");
    if (it.errorRates) doc.addChart(ChartKind::ErrorRates, "그림 3. 임계값에 따른 FMR(t), FNMR(t)");
    if (it.roc) doc.addChart(ChartKind::Roc, "그림 4. ROC 곡선 (FMR 대비 본인 수락률)");
    doc.addNote("그래프는 report/figures 폴더에 SVG, PDF, EMF 벡터 형식으로 별도 저장됩니다.");
}

void ReportBuilder::addFailures(ReportDocument& doc, size_t maxRows) const {
    doc.addHeading1("4. 오류 및 이상 동작");

    // 상태별 호출 수: [KISA_Enroll, KISA_Attempt, KISA_Compare]
    std::map<std::string, std::array<size_t, 3>> byStatus;
    for (int s : m_plan.enrollSamples)
        if (m_run.enrolls[s].done) byStatus[toString(m_run.enrolls[s].status)][0]++;
    for (int s : m_plan.probeSamples)
        if (m_run.attempts[s].done) byStatus[toString(m_run.attempts[s].status)][1]++;
    for (const CompareRecord& c : m_run.compares)
        if (c.done) byStatus[toString(c.status)][2]++;
    Table summary{{"상태", "KISA_Enroll", "KISA_Attempt", "KISA_Compare"}};
    for (const auto& [status, n] : byStatus) summary.push_back({status, std::to_string(n[0]), std::to_string(n[1]), std::to_string(n[2])});
    doc.addTable(summary);
    doc.addNote("FAIL: 함수가 실패 반환 / TIMEOUT: 제한 시간 초과로 강제 종료 / CRASH: 예외 또는 프로세스 비정상 종료 / "
                "MISMATCH: 성공 반환이지만 출력이 규격과 불일치 / SKIPPED: 필요한 템플릿이 없어 미수행 / READ_ERROR: 영상 읽기 실패");

    // 실패한 호출 목록 (최대 maxRows 줄)
    Table list{{"함수", "대상", "상태", "반환값", "오류코드", "알고리즘 메시지", "평가 프로그램 판단"}};
    size_t total = 0;
    auto addRow = [&](const std::string& function, const std::string& target, const CallRecord& r) {
        if (total++ < maxRows)
            list.push_back({function, target, toString(r.status), std::to_string(r.ret), std::to_string(r.errorCode), r.message, r.detail});
    };
    for (int s : m_plan.enrollSamples)
        if (m_run.enrolls[s].done && !m_run.enrolls[s].ok()) addRow("KISA_Enroll", m_db.sample(s).id, m_run.enrolls[s]);
    for (int s : m_plan.probeSamples)
        if (m_run.attempts[s].done && !m_run.attempts[s].ok()) addRow("KISA_Attempt", m_db.sample(s).id, m_run.attempts[s]);
    for (size_t i = 0; i < m_run.compares.size(); ++i) {
        const CompareRecord& r = m_run.compares[i];
        if (!r.done || r.ok() || r.status == CallStatus::Skipped) continue;
        const Comparison& c = m_plan.comparisons[i];
        addRow("KISA_Compare", m_db.sample(c.enroll).id + " vs " + m_db.sample(c.probe).id + (c.genuine ? " (G)" : " (I)"), r);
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
    doc.addHeading1("부록. 적용 수식");
    doc.addTable({{"항목", "정의"},
                  {"FTE", "N_EF / N_Enroll (등록 영상 읽기 실패, 실패 반환, 시간 초과, 비정상 종료 포함)"},
                  {"FTA", "인식용 영상에서 템플릿을 만들지 못한 비율 (KISA 안내서 정의)"},
                  {"REJ_genuine / REJ_impostor", "N_MF / N_match attempted (실제 수행한 매칭 중 실패 비율)"},
                  {"FMR(t)", "N_I,s>=t / N_I  (N_I: 사전 정의된 전체 타인 시도 수)"},
                  {"FNMR(t)", "(N_G,EF + N_G,MF + N_G,s<t) / N_G  (N_G: 사전 정의된 전체 본인 시도 수)"},
                  {"EER", "t1 = max{t | FNMR(t) <= FMR(t)}, t2 = min{t | FNMR(t) >= FMR(t)}, EER = (EER_low + EER_high) / 2 "
                          "(FMR(t) = FNMR(t)인 t가 있으면 그 값)"},
                  {"EER*", "FMR*(t) = card{ims >= t} / (NIRA - REJ_NIRA), FNMR*(t) = card{gms < t} / (NGRA - REJ_NGRA) 로 구한 EER"},
                  {"ZeroFMR / ZeroFNMR", "FMR = 0 %에서 최저 FNMR / FNMR = 0 %에서 최저 FMR"},
                  {"FMR100 / FMR1000", "FMR <= 1 % / FMR <= 0.1 % 에서 최저 FNMR"},
                  {"임계값 t", "관측된 모든 점수 (본인 ∪ 타인), 그래프는 모든 점수보다 큰 임계값 1개 추가"}});
}

}  // namespace fpe

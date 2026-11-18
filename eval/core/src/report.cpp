#include "eval/report.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <sstream>

#include "eval/protocol.h"
#include "eval/zip.h"

namespace fpe {

// ------------------------------------------------------------------------------------------- statistics
RunStats computeRunStats(const Plan& plan, const RunResult& run) {
    RunStats s;
    double se = 0, sa = 0, sm = 0, smg = 0, smi = 0, te = 0, ta = 0;
    size_t ne = 0, na = 0, nm = 0, nmg = 0, nmi = 0, nte = 0, nta = 0;
    for (int i : plan.enrollSamples) {
        const auto& r = run.enrolls[i];
        if (!r.done || r.status == CallStatus::ReadError || r.status == CallStatus::Skipped) continue;
        if (r.status == CallStatus::Ok || r.status == CallStatus::Fail || r.status == CallStatus::Mismatch) {
            se += r.algoMs, ++ne, s.enrollMaxMs = std::max(s.enrollMaxMs, r.algoMs);
        }
        if (r.status == CallStatus::Ok) te += r.size, ++nte, s.enrollTplMax = std::max(s.enrollTplMax, r.size);
    }
    for (int i : plan.probeSamples) {
        const auto& r = run.attempts[i];
        if (!r.done || r.status == CallStatus::ReadError || r.status == CallStatus::Skipped) continue;
        if (r.status == CallStatus::Ok || r.status == CallStatus::Fail || r.status == CallStatus::Mismatch) {
            sa += r.algoMs, ++na, s.attemptMaxMs = std::max(s.attemptMaxMs, r.algoMs);
        }
        if (r.status == CallStatus::Ok) ta += r.size, ++nta, s.attemptTplMax = std::max(s.attemptTplMax, r.size);
    }
    for (size_t i = 0; i < run.compares.size(); ++i) {
        const auto& r = run.compares[i];
        if (!r.done || (r.status != CallStatus::Ok && r.status != CallStatus::Fail && r.status != CallStatus::Mismatch)) continue;
        sm += r.algoMs, ++nm, s.matchMaxMs = std::max(s.matchMaxMs, r.algoMs);
        if (plan.comparisons[i].genuine) smg += r.algoMs, ++nmg;
        else smi += r.algoMs, ++nmi;
    }
    s.enrollAvgMs = ne ? se / ne : 0, s.attemptAvgMs = na ? sa / na : 0;
    s.matchAvgMs = nm ? sm / nm : 0, s.matchGenuineAvgMs = nmg ? smg / nmg : 0, s.matchImpostorAvgMs = nmi ? smi / nmi : 0;
    s.enrollTplAvg = nte ? te / nte : 0, s.attemptTplAvg = nta ? ta / nta : 0;
    s.enrollCalls = ne, s.attemptCalls = na, s.matchCalls = nm;
    return s;
}

namespace {

// ------------------------------------------------------------------------------------------- document model
struct Block {
    enum class Kind { Title, Heading1, Heading2, Paragraph, Note, Table, Chart } kind;
    std::string text;
    std::vector<std::vector<std::string>> rows;  // Table: first row is the header
    ChartKind chart = ChartKind::Det;
};

using Doc = std::vector<Block>;
void h1(Doc& d, const std::string& t) { d.push_back({Block::Kind::Heading1, t, {}}); }
void h2(Doc& d, const std::string& t) { d.push_back({Block::Kind::Heading2, t, {}}); }
void para(Doc& d, const std::string& t) { d.push_back({Block::Kind::Paragraph, t, {}}); }
void note(Doc& d, const std::string& t) { d.push_back({Block::Kind::Note, t, {}}); }
void table(Doc& d, std::vector<std::vector<std::string>> rows) { d.push_back({Block::Kind::Table, "", std::move(rows)}); }
void chart(Doc& d, ChartKind k, const std::string& caption) {
    Block b{Block::Kind::Chart, caption, {}};
    b.chart = k;
    d.push_back(b);
}

std::string pct(double v, int dec = 3) { return std::isnan(v) ? "N/A" : formatDouble(100.0 * v, dec) + " %"; }
std::string thr(double t) { return std::isnan(t) ? "-" : "t = " + formatDouble(t, 4); }
std::string cnt(size_t a, size_t b) { return std::to_string(a) + " / " + std::to_string(b); }
std::string ms(double v) { return formatDouble(v, 2) + " ms"; }
std::string bytesText(double v) {
    if (v >= 1024 * 1024) return formatDouble(v / (1024.0 * 1024.0), 2) + " MB";
    if (v >= 1024) return formatDouble(v / 1024.0, 1) + " KB";
    return formatDouble(v, 0) + " B";
}

}  // namespace

std::vector<std::vector<std::string>> resultTable(const Plan& plan, const RunResult& run, const Metrics& m, const ReportItems& it) {
    const RunStats st = computeRunStats(plan, run);
    std::vector<std::vector<std::string>> res{{"평가 항목", "결과", "비고"}};
    if (it.fte) res.push_back({"FTE", pct(m.fte), "등록 실패 " + cnt(m.nEnrollFail, m.nEnroll)});
    if (it.fta) res.push_back({"FTA", pct(m.fta), "인식 템플릿 실패 " + cnt(m.nProbeFail, m.nProbe)});
    if (it.rej) {
        res.push_back({"REJ_genuine", pct(m.rejGenuine), "N_G,MF / N_G,match attempted = " + cnt(m.nGAttempted - m.nGOk, m.nGAttempted)});
        res.push_back({"REJ_impostor", pct(m.rejImpostor), "N_I,MF / N_I,match attempted = " + cnt(m.nIAttempted - m.nIOk, m.nIAttempted)});
    }
    if (it.eer)
        res.push_back({"EER", pct(m.eer.eer),
                       m.eer.exact ? "FMR(t) = FNMR(t) at " + thr(m.eer.t1)
                                   : "[" + pct(m.eer.low) + ", " + pct(m.eer.high) + "], t1 = " + formatDouble(m.eer.t1, 4) +
                                         ", t2 = " + formatDouble(m.eer.t2, 4)});
    if (it.eerStar) res.push_back({"EER*", pct(m.eerStar.eer), "성공한 비교만 사용 (실패가 없으면 EER과 동일)"});
    if (it.zeroFmr) res.push_back({"ZeroFMR", pct(m.zeroFmr.value), "FMR = 0 % 에서 최저 FNMR, " + thr(m.zeroFmr.threshold)});
    if (it.zeroFnmr)
        res.push_back({"ZeroFNMR", pct(m.zeroFnmr.value),
                       m.zeroFnmr.defined() ? "FNMR = 0 % 에서 최저 FMR, " + thr(m.zeroFnmr.threshold)
                                            : "FNMR = 0 % 에 도달하는 임계값 없음 (실패 또는 0점 본인 비교 존재)"});
    if (it.fmr100) res.push_back({"FMR100", pct(m.fmr100.value), "FMR <= 1 % 에서 최저 FNMR, " + thr(m.fmr100.threshold)});
    if (it.fmr1000) res.push_back({"FMR1000", pct(m.fmr1000.value), "FMR <= 0.1 % 에서 최저 FNMR, " + thr(m.fmr1000.threshold)});
    if (it.enrollTime) {
        res.push_back({"평균 등록 시간", ms(st.enrollAvgMs), "KISA_Enroll " + std::to_string(st.enrollCalls) + "회, 최대 " + ms(st.enrollMaxMs)});
        res.push_back({"평균 인식 템플릿 추출 시간", ms(st.attemptAvgMs), "KISA_Attempt " + std::to_string(st.attemptCalls) + "회, 최대 " + ms(st.attemptMaxMs)});
    }
    if (it.matchTime) {
        res.push_back({"평균 매칭 시간 (전체)", ms(st.matchAvgMs), "KISA_Compare " + std::to_string(st.matchCalls) + "회, 최대 " + ms(st.matchMaxMs)});
        res.push_back({"평균 매칭 시간 (본인)", ms(st.matchGenuineAvgMs), ""});
        res.push_back({"평균 매칭 시간 (타인)", ms(st.matchImpostorAvgMs), ""});
    }
    if (it.templateSize) {
        res.push_back({"등록 템플릿 크기", bytesText(st.enrollTplAvg) + " (평균)", "최대 " + bytesText(st.enrollTplMax)});
        res.push_back({"인식 템플릿 크기", bytesText(st.attemptTplAvg) + " (평균)", "최대 " + bytesText(st.attemptTplMax)});
    }
    return res;
}

namespace {

Doc buildDocument(const Database& db, const Plan& plan, const RunResult& run, const Metrics& m, const ReportOptions& o) {
    const ReportItems& it = o.items;
    const RunConfig& cfg = run.config;
    const SensorProfile* sp = findSensor(cfg.iType);
    const RunStats st = computeRunStats(plan, run);
    Doc d;
    d.push_back({Block::Kind::Title, o.title, {}});
    para(d, "생성: " + nowIso() + "  |  평가 ID: " + toUtf8(run.runDir.filename()) +
                (run.cancelled ? "  |  [중단된 평가: 완료된 비교만 집계]" : ""));

    // ---- 1. overview
    if (it.overview) {
        h1(d, "1. 평가 개요");
        std::error_code ec;
        const auto dllSize = fs::exists(cfg.dll, ec) ? fs::file_size(cfg.dll, ec) : 0;
        table(d, {{"구분", "내용"},
                  {"알고리즘 파일", toUtf8(cfg.dll.filename())},
                  {"경로", toUtf8(cfg.dll)},
                  {"크기 / SHA-256", bytesText(double(dllSize)) + " / " + run.dllSha256},
                  {"구조", std::to_string(run.dllBits) + "-bit DLL (" + run.hostInfo + ")"},
                  {"테스트 DB", toUtf8(db.root())},
                  {"DB 구성", db.summary() + " (파일명 규칙: " + db.schemeName() + ")"},
                  {"센서 (iType)", std::to_string(cfg.iType) + (sp ? std::string(" - ") + sp->name + ", " + std::to_string(sp->width) + "x" +
                                                                     std::to_string(sp->height) : std::string())},
                  {"시험 규칙", plan.rulesText},
                  {"규칙 출처", plan.source + " (seed " + std::to_string(plan.seed) + ")"},
                  {"시험 규모", std::to_string(plan.enrollSamples.size()) + " 등록 + " + std::to_string(plan.probeSamples.size()) +
                                    " 인식 템플릿, 본인 비교 " + std::to_string(plan.genuineCount()) + "회, 타인 비교 " +
                                    std::to_string(plan.impostorCount()) + "회"},
                  {"병렬 실행 / 제한 시간", std::to_string(cfg.workers) + "개 프로세스 / 추출 " + std::to_string(cfg.extractTimeoutMs) +
                                                " ms, 비교 " + std::to_string(cfg.compareTimeoutMs) + " ms"},
                  {"점수 처리", toString(cfg.scorePolicy)},
                  {"적용 수식", std::string("EER: ") +
                                    (cfg.metricOptions.eerMethod == MetricOptions::EerMethod::FvcEstimate ? "FVC 추정(t1, t2)" : "선형 보간") +
                                    ", 인식 템플릿 실패: " +
                                    (cfg.metricOptions.probeFailure == MetricOptions::ProbeFailure::AsEnrollFailure ? "N_EF로 집계" : "N_MF로 집계")},
                  {"수행 시간", run.startedAt + " ~ " + run.finishedAt + " (" + formatDouble(run.elapsedSec, 1) + " s, 프로세스 재시작 " +
                                    std::to_string(run.workerRestarts) + "회)"},
                  {"생성물 폴더", toUtf8(run.runDir) + " (템플릿: " + toUtf8(run.templateDir) + ")"}});
    }

    // ---- 2. results
    h1(d, "2. 성능 평가 결과");
    table(d, resultTable(plan, run, m, it));
    note(d, "시간은 알고리즘 함수 호출 구간만 측정한 값입니다 (프로세스 간 통신 제외).");

    if (it.verdict) {
        h2(d, "K-NBTC 인증 기준 대비");
        const bool valid = m.fte < 0.05 && m.fta < 0.05;
        const bool pass = !std::isnan(m.eer.eer) && m.eer.eer <= 0.01;
        table(d, {{"기준", "값", "판정"},
                  {"시험 유효성: FTE, FTA < 5 %", pct(m.fte) + ", " + pct(m.fta), valid ? "PASS" : "FAIL (결과 무효)"},
                  {"지문인식 인증 기준: EER <= 1 %", pct(m.eer.eer), pass ? "PASS" : "FAIL"}});
    }
    if (it.counts) {
        h2(d, "시도 횟수");
        table(d, {{"구분", "사전 정의 시도 (N)", "등록/템플릿 실패 (N_EF)", "매칭 실패 (N_MF)", "매칭 수행", "성공"},
                  {"본인 (Genuine)", std::to_string(m.nG), std::to_string(m.nGEF), std::to_string(m.nGMF), std::to_string(m.nGAttempted),
                   std::to_string(m.nGOk)},
                  {"타인 (Impostor)", std::to_string(m.nI), std::to_string(m.nIEF), std::to_string(m.nIMF), std::to_string(m.nIAttempted),
                   std::to_string(m.nIOk)}});
    }

    // ---- 3. charts
    if (it.det || it.distribution || it.errorRates || it.roc) {
        h1(d, "3. 성능 그래프");
        if (it.det) chart(d, ChartKind::Det, "그림 1. DET 곡선 (FMR100 / FMR1000 / FMR10000 표시)");
        if (it.distribution) chart(d, ChartKind::ScoreDistribution, "그림 2. 본인/타인 점수 분포");
        if (it.errorRates) chart(d, ChartKind::ErrorRates, "그림 3. 임계값에 따른 FMR(t), FNMR(t)");
        if (it.roc) chart(d, ChartKind::Roc, "그림 4. ROC 곡선 (FMR 대비 본인 수락률)");
        note(d, "그래프는 report/figures 폴더에 SVG, PDF, EMF 벡터 형식으로 별도 저장됩니다.");
    }

    // ---- 4. failures
    if (it.failures) {
        h1(d, "4. 오류 및 이상 동작");
        std::map<std::string, std::array<size_t, 3>> byStatus;
        for (int s : plan.enrollSamples)
            if (run.enrolls[s].done) byStatus[toString(run.enrolls[s].status)][0]++;
        for (int s : plan.probeSamples)
            if (run.attempts[s].done) byStatus[toString(run.attempts[s].status)][1]++;
        for (const auto& c : run.compares)
            if (c.done) byStatus[toString(c.status)][2]++;
        std::vector<std::vector<std::string>> t{{"상태", "KISA_Enroll", "KISA_Attempt", "KISA_Compare"}};
        for (auto& [k, v] : byStatus) t.push_back({k, std::to_string(v[0]), std::to_string(v[1]), std::to_string(v[2])});
        table(d, t);
        note(d, "FAIL: 함수가 실패 반환 / TIMEOUT: 제한 시간 초과로 강제 종료 / CRASH: 예외 또는 프로세스 비정상 종료 / "
                "MISMATCH: 성공 반환이지만 출력이 규격과 불일치 / SKIPPED: 필요한 템플릿이 없어 미수행 / READ_ERROR: 영상 읽기 실패");

        std::vector<std::vector<std::string>> f{{"함수", "대상", "상태", "반환값", "오류코드", "알고리즘 메시지", "평가 프로그램 판단"}};
        const auto& S = db.samples();
        size_t shown = 0, total = 0;
        auto addExtract = [&](const ExtractRecord& r) {
            if (!r.done || r.status == CallStatus::Ok) return;
            ++total;
            if (shown++ < o.maxFailureRows)
                f.push_back({r.enroll ? "KISA_Enroll" : "KISA_Attempt", S[r.sample].id, toString(r.status), std::to_string(r.ret),
                             std::to_string(r.errorCode), r.message, r.detail});
        };
        for (int s : plan.enrollSamples) addExtract(run.enrolls[s]);
        for (int s : plan.probeSamples) addExtract(run.attempts[s]);
        for (size_t i = 0; i < run.compares.size(); ++i) {
            const auto& r = run.compares[i];
            if (!r.done || r.status == CallStatus::Ok || r.status == CallStatus::Skipped) continue;
            ++total;
            if (shown++ < o.maxFailureRows) {
                const Comparison& c = plan.comparisons[i];
                f.push_back({"KISA_Compare", S[c.enroll].id + " vs " + S[c.probe].id + (c.genuine ? " (G)" : " (I)"), toString(r.status),
                             std::to_string(r.ret), std::to_string(r.errorCode), r.message, r.detail});
            }
        }
        if (total == 0) para(d, "실패하거나 이상 동작한 호출이 없습니다.");
        else {
            table(d, f);
            if (total > o.maxFailureRows)
                note(d, "전체 " + std::to_string(total) + "건 중 " + std::to_string(o.maxFailureRows) + "건만 표시. 전체 목록은 logs/extract.csv, logs/compare.csv 참고.");
        }
    }

    // ---- appendix
    if (it.formulas) {
        h1(d, "부록. 적용 수식");
        table(d, {{"항목", "정의"},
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
    return d;
}

// ------------------------------------------------------------------------------------------- HTML
std::string html(const std::string& s) {
    std::string o;
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            default: o += c;
        }
    }
    return o;
}

std::string cellClass(const std::string& v) {
    if (v.rfind("PASS", 0) == 0) return " class=\"pass\"";
    if (v.rfind("FAIL", 0) == 0 || v == "CRASH" || v == "TIMEOUT" || v == "MISMATCH") return " class=\"fail\"";
    return "";
}

std::string renderHtml(const Doc& d, const Metrics& m, const ChartStyle& cs) {
    std::ostringstream o;
    o << "<!DOCTYPE html>\n<html lang=\"ko\"><head><meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n<title>"
      << html(d.front().text) << "</title>\n<style>\n"
      << ":root{--fg:#1d2330;--muted:#5d6675;--line:#d9dee7;--head:#eef2f8;--accent:#1f4fa8;--pass:#18794e;--fail:#c4320a}\n"
         "body{font-family:'Malgun Gothic','Apple SD Gothic Neo',Segoe UI,sans-serif;color:var(--fg);max-width:1040px;margin:32px auto;"
         "padding:0 20px;line-height:1.55;background:#fff}\n"
         "h1.title{font-size:26px;margin:0 0 4px;color:var(--accent)}h1{font-size:20px;border-bottom:2px solid var(--accent);padding-bottom:4px;margin-top:36px}"
         "h2{font-size:16px;margin-top:22px}\n"
         "p.meta{color:var(--muted);margin:0 0 18px}p.note{color:var(--muted);font-size:13px}\n"
         "table{border-collapse:collapse;width:100%;margin:10px 0;font-size:14px}th,td{border:1px solid var(--line);padding:6px 9px;"
         "text-align:left;vertical-align:top;word-break:break-word}th{background:var(--head)}tr:nth-child(even) td{background:#fafbfd}\n"
         "td.pass{color:var(--pass);font-weight:bold}td.fail{color:var(--fail);font-weight:bold}\n"
         "figure{margin:18px 0;text-align:center}figure svg{max-width:100%;height:auto;border:1px solid var(--line)}"
         "figcaption{color:var(--muted);font-size:13px;margin-top:6px}\n"
         "@media print{body{margin:0}h1{break-after:avoid}figure{break-inside:avoid}}\n"
         "</style></head><body>\n";
    for (const auto& b : d) {
        switch (b.kind) {
            case Block::Kind::Title: o << "<h1 class=\"title\">" << html(b.text) << "</h1>\n"; break;
            case Block::Kind::Heading1: o << "<h1>" << html(b.text) << "</h1>\n"; break;
            case Block::Kind::Heading2: o << "<h2>" << html(b.text) << "</h2>\n"; break;
            case Block::Kind::Paragraph: o << "<p class=\"meta\">" << html(b.text) << "</p>\n"; break;
            case Block::Kind::Note: o << "<p class=\"note\">" << html(b.text) << "</p>\n"; break;
            case Block::Kind::Table: {
                o << "<table>\n<tr>";
                for (const auto& h : b.rows.front()) o << "<th>" << html(h) << "</th>";
                o << "</tr>\n";
                for (size_t r = 1; r < b.rows.size(); ++r) {
                    o << "<tr>";
                    for (const auto& c : b.rows[r]) o << "<td" << cellClass(c) << ">" << html(c) << "</td>";
                    o << "</tr>\n";
                }
                o << "</table>\n";
                break;
            }
            case Block::Kind::Chart: {
                std::string svg = chartSvg(b.chart, m, cs);
                svg.erase(0, svg.find("<svg"));
                o << "<figure>" << svg << "<figcaption>" << html(b.text) << " &middot; <a href=\"figures/" << chartFileStem(b.chart)
                  << ".svg\">SVG</a> <a href=\"figures/" << chartFileStem(b.chart) << ".pdf\">PDF</a></figcaption></figure>\n";
                break;
            }
        }
    }
    o << "</body></html>\n";
    return o.str();
}

// ------------------------------------------------------------------------------------------- DOCX
std::string xml(const std::string& s) { return html(s); }

std::string run(const std::string& text, bool bold = false, const char* color = nullptr, int halfPts = 0) {
    std::string pr;
    if (bold) pr += "<w:b/>";
    if (color) pr += std::string("<w:color w:val=\"") + color + "\"/>";
    if (halfPts) pr += "<w:sz w:val=\"" + std::to_string(halfPts) + "\"/><w:szCs w:val=\"" + std::to_string(halfPts) + "\"/>";
    return "<w:r>" + (pr.empty() ? "" : "<w:rPr>" + pr + "</w:rPr>") + "<w:t xml:space=\"preserve\">" + xml(text) + "</w:t></w:r>";
}

std::string paragraph(const std::string& style, const std::string& runs, const char* align = nullptr) {
    std::string ppr = style.empty() ? "" : "<w:pStyle w:val=\"" + style + "\"/>";
    if (align) ppr += std::string("<w:jc w:val=\"") + align + "\"/>";
    return "<w:p>" + (ppr.empty() ? "" : "<w:pPr>" + ppr + "</w:pPr>") + runs + "</w:p>";
}

// Column widths in fiftieths of a percent (Word "pct" units, 5000 = 100 %).
std::vector<int> columnWidths(size_t n) {
    switch (n) {
        case 2: return {1250, 3750};
        case 3: return {1300, 1400, 2300};
        case 4: return {1400, 1200, 1200, 1200};
        default: return std::vector<int>(n, static_cast<int>(5000 / std::max<size_t>(1, n)));
    }
}

std::string docxTable(const std::vector<std::vector<std::string>>& rows) {
    const std::vector<int> widths = columnWidths(rows.empty() ? 0 : rows.front().size());
    std::string t = "<w:tbl><w:tblPr><w:tblStyle w:val=\"ReportTable\"/><w:tblW w:w=\"5000\" w:type=\"pct\"/>"
                    "<w:tblBorders><w:top w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/><w:left w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/>"
                    "<w:bottom w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/><w:right w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/>"
                    "<w:insideH w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/><w:insideV w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/></w:tblBorders>"
                    "<w:tblCellMar><w:left w:w=\"90\" w:type=\"dxa\"/><w:right w:w=\"90\" w:type=\"dxa\"/></w:tblCellMar></w:tblPr>";
    for (size_t r = 0; r < rows.size(); ++r) {
        t += r == 0 ? "<w:tr><w:trPr><w:tblHeader/></w:trPr>" : "<w:tr>";
        for (const auto& c : rows[r]) {
            const char* color = nullptr;
            if (r > 0 && c.rfind("PASS", 0) == 0) color = "18794E";
            if (r > 0 && (c.rfind("FAIL", 0) == 0 || c == "CRASH" || c == "TIMEOUT" || c == "MISMATCH")) color = "C4320A";
            const size_t col = &c - &rows[r][0];
            const std::string width = col < widths.size() ? "<w:tcW w:w=\"" + std::to_string(widths[col]) + "\" w:type=\"pct\"/>" : "";
            t += "<w:tc><w:tcPr>" + width + std::string(r == 0 ? "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"E8EDF5\"/>" : "") + "</w:tcPr>" +
                 paragraph("TableText", run(c, r == 0 || color != nullptr, color)) + "</w:tc>";
        }
        t += "</w:tr>";
    }
    return t + "</w:tbl>" + paragraph("", "");
}

std::string docxImage(const std::string& relId, int id, const std::string& name, long cx, long cy) {
    const std::string sid = std::to_string(id);
    return "<w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr><w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\">"
           "<wp:extent cx=\"" + std::to_string(cx) + "\" cy=\"" + std::to_string(cy) + "\"/><wp:docPr id=\"" + sid + "\" name=\"" + name +
           "\"/><a:graphic xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">"
           "<a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
           "<pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:nvPicPr><pic:cNvPr id=\"" + sid +
           "\" name=\"" + name + "\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"" + relId +
           "\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" +
           std::to_string(cx) + "\" cy=\"" + std::to_string(cy) +
           "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic>"
           "</wp:inline></w:drawing></w:r></w:p>";
}

const char* kStyles =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
    "<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Malgun Gothic\" w:hAnsi=\"Malgun Gothic\" w:eastAsia=\"Malgun Gothic\" w:cs=\"Malgun Gothic\"/>"
    "<w:sz w:val=\"20\"/><w:szCs w:val=\"20\"/><w:lang w:val=\"en-US\" w:eastAsia=\"ko-KR\"/></w:rPr></w:rPrDefault>"
    "<w:pPrDefault><w:pPr><w:spacing w:after=\"80\" w:line=\"276\" w:lineRule=\"auto\"/></w:pPr></w:pPrDefault></w:docDefaults>"
    "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Title\"><w:name w:val=\"Title\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:spacing w:after=\"60\"/></w:pPr>"
    "<w:rPr><w:b/><w:color w:val=\"1F4FA8\"/><w:sz w:val=\"40\"/><w:szCs w:val=\"40\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/>"
    "<w:pPr><w:keepNext/><w:spacing w:before=\"360\" w:after=\"120\"/><w:pBdr><w:bottom w:val=\"single\" w:sz=\"8\" w:color=\"1F4FA8\"/></w:pBdr>"
    "<w:outlineLvl w:val=\"0\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"30\"/><w:szCs w:val=\"30\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading2\"><w:name w:val=\"heading 2\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/>"
    "<w:pPr><w:keepNext/><w:spacing w:before=\"240\" w:after=\"80\"/><w:outlineLvl w:val=\"1\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"24\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Note\"><w:name w:val=\"Note\"/><w:basedOn w:val=\"Normal\"/><w:rPr><w:color w:val=\"5D6675\"/>"
    "<w:sz w:val=\"17\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Caption\"><w:name w:val=\"caption\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:jc w:val=\"center\"/></w:pPr>"
    "<w:rPr><w:color w:val=\"5D6675\"/><w:sz w:val=\"18\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"TableText\"><w:name w:val=\"Table Text\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:pPr><w:spacing w:before=\"20\" w:after=\"20\"/></w:pPr><w:rPr><w:sz w:val=\"18\"/></w:rPr></w:style>"
    "<w:style w:type=\"table\" w:styleId=\"ReportTable\"><w:name w:val=\"Report Table\"/></w:style>"
    "</w:styles>";

bool renderDocx(const Doc& d, const Metrics& m, const ChartStyle& cs, const fs::path& out, const fs::path& tmpDir, std::string* error) {
    std::string body;
    std::vector<std::pair<std::string, std::vector<uint8_t>>> media;  // name -> EMF bytes
    std::string rels =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rIdStyles\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>";
    int img = 0;
    for (const auto& b : d) {
        switch (b.kind) {
            case Block::Kind::Title: body += paragraph("Title", run(b.text)); break;
            case Block::Kind::Heading1: body += paragraph("Heading1", run(b.text)); break;
            case Block::Kind::Heading2: body += paragraph("Heading2", run(b.text)); break;
            case Block::Kind::Paragraph: body += paragraph("", run(b.text, false, "5D6675")); break;
            case Block::Kind::Note: body += paragraph("Note", run(b.text)); break;
            case Block::Kind::Table: body += docxTable(b.rows); break;
            case Block::Kind::Chart: {
                ++img;
                const std::string name = std::string(chartFileStem(b.chart)) + ".emf";
                fs::path f = tmpDir / name;
                std::vector<uint8_t> bytes;
                if (!chartEmf(b.chart, m, cs, f) || !readFileBytes(f, bytes)) {
                    if (error) *error = "cannot render chart " + name;
                    return false;
                }
                media.push_back({name, std::move(bytes)});
                const std::string rid = "rIdImg" + std::to_string(img);
                rels += "<Relationship Id=\"" + rid + "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/" +
                        name + "\"/>";
                const long cx = 5040000, cy = cx * 3 / 4;  // 14 cm wide, 4:3 (two figures per A4 page)
                body += docxImage(rid, img, name, cx, cy);
                body += paragraph("Caption", run(b.text));
                break;
            }
        }
    }
    rels += "</Relationships>";
    const std::string document =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
        "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
        "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
        "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><w:body>" +
        body +
        "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:pgMar w:top=\"1134\" w:right=\"1134\" w:bottom=\"1134\" w:left=\"1134\" "
        "w:header=\"709\" w:footer=\"709\" w:gutter=\"0\"/></w:sectPr></w:body></w:document>";
    const std::string contentTypes =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Default Extension=\"emf\" ContentType=\"image/x-emf\"/>"
        "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
        "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
        "</Types>";
    const std::string rootRels =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
        "</Relationships>";
    const std::string core =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
        "xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:title>" + xml(d.front().text) + "</dc:title><dc:creator>fpeval</dc:creator></cp:coreProperties>";

    ZipWriter z;
    z.add("[Content_Types].xml", contentTypes);
    z.add("_rels/.rels", rootRels);
    z.add("docProps/core.xml", core);
    z.add("word/document.xml", document);
    z.add("word/styles.xml", kStyles);
    z.add("word/_rels/document.xml.rels", rels);
    for (const auto& [name, bytes] : media) z.add("word/media/" + name, bytes.data(), bytes.size());
    std::vector<uint8_t> zip = z.finish();
    if (!writeFileBytes(out, zip.data(), zip.size())) {
        if (error) *error = "cannot write " + toUtf8(out) + " (is it open in Word?)";
        return false;
    }
    return true;
}

// ------------------------------------------------------------------------------------------- data files
std::string curveCsv(const Metrics& m) {
    std::ostringstream o;
    o << "threshold,fmr,fnmr,fmr_star,fnmr_star\n";
    for (size_t i = 0; i < m.curve.size(); ++i) {
        o << formatDouble(m.curve[i].t, 6) << ',' << formatDouble(m.curve[i].fmr, 8) << ',' << formatDouble(m.curve[i].fnmr, 8);
        if (i < m.curveStar.size()) o << ',' << formatDouble(m.curveStar[i].fmr, 8) << ',' << formatDouble(m.curveStar[i].fnmr, 8);
        o << '\n';
    }
    return o.str();
}

std::string metricsCsv(const Metrics& m, const RunStats& s) {
    std::ostringstream o;
    auto row = [&](const char* k, double v) { o << k << ',' << formatDouble(v, 8) << '\n'; };
    o << "metric,value\n";
    row("FTE", m.fte);
    row("FTA", m.fta);
    row("REJ_genuine", m.rejGenuine);
    row("REJ_impostor", m.rejImpostor);
    row("EER", m.eer.eer);
    row("EER_low", m.eer.low);
    row("EER_high", m.eer.high);
    row("EER_t1", m.eer.t1);
    row("EER_t2", m.eer.t2);
    row("EER_star", m.eerStar.eer);
    row("ZeroFMR", m.zeroFmr.value);
    row("ZeroFNMR", m.zeroFnmr.value);
    row("FMR100", m.fmr100.value);
    row("FMR1000", m.fmr1000.value);
    row("FMR10000", m.fmr10000.value);
    row("N_G", double(m.nG));
    row("N_G_EF", double(m.nGEF));
    row("N_G_MF", double(m.nGMF));
    row("N_I", double(m.nI));
    row("N_I_EF", double(m.nIEF));
    row("N_I_MF", double(m.nIMF));
    row("enroll_avg_ms", s.enrollAvgMs);
    row("attempt_avg_ms", s.attemptAvgMs);
    row("match_avg_ms", s.matchAvgMs);
    row("match_genuine_avg_ms", s.matchGenuineAvgMs);
    row("match_impostor_avg_ms", s.matchImpostorAvgMs);
    row("enroll_template_avg_bytes", s.enrollTplAvg);
    row("enroll_template_max_bytes", s.enrollTplMax);
    return o.str();
}
}  // namespace

bool writeReport(const Database& db, const Plan& plan, const RunResult& run, const Metrics& m, const ReportOptions& opt,
                 ReportFiles& files, std::string* error) {
    files = ReportFiles{};
    const fs::path dir = opt.dir.empty() ? run.runDir / "report" : opt.dir;
    std::error_code ec;
    fs::create_directories(dir / "figures", ec);
    if (ec) {
        if (error) *error = "cannot create " + toUtf8(dir);
        return false;
    }
    ChartStyle cs;
    cs.subtitle = opt.databaseLabel.empty() ? toUtf8(db.root().filename()) : opt.databaseLabel;
    cs.histogramBins = opt.histogramBins;
    const Doc doc = buildDocument(db, plan, run, m, opt);

    auto keep = [&](const fs::path& p, std::vector<fs::path>& list) {
        list.push_back(p);
        files.all.push_back(p);
    };
    if (opt.figures) {
        const ReportItems& it = opt.items;
        std::vector<ChartKind> kinds;
        if (it.det) kinds.push_back(ChartKind::Det);
        if (it.distribution) kinds.push_back(ChartKind::ScoreDistribution);
        if (it.errorRates) kinds.push_back(ChartKind::ErrorRates);
        if (it.roc) kinds.push_back(ChartKind::Roc);
        for (ChartKind k : kinds) {
            const fs::path base = dir / "figures" / chartFileStem(k);
            fs::path svg = base, pdf = base, emf = base;
            svg += ".svg";
            pdf += ".pdf";
            emf += ".emf";
            const std::vector<uint8_t> pdfBytes = chartPdf(k, m, cs);
            if (!writeTextFile(svg, chartSvg(k, m, cs)) || !writeFileBytes(pdf, pdfBytes.data(), pdfBytes.size()) ||
                !chartEmf(k, m, cs, emf)) {
                if (error) *error = "cannot write figures to " + toUtf8(dir / "figures");
                return false;
            }
            keep(svg, files.figures);
            keep(pdf, files.figures);
            keep(emf, files.figures);
        }
    }
    if (opt.dataCsv) {
        fs::create_directories(dir / "data", ec);
        const fs::path c1 = dir / "data" / "error_curve.csv", c2 = dir / "data" / "metrics.csv";
        writeTextFile(c1, curveCsv(m));
        writeTextFile(c2, metricsCsv(m, computeRunStats(plan, run)));
        keep(c1, files.data);
        keep(c2, files.data);
    }
    if (opt.html) {
        files.html = dir / "report.html";
        if (!writeTextFile(files.html, renderHtml(doc, m, cs))) {
            if (error) *error = "cannot write " + toUtf8(files.html);
            return false;
        }
        files.all.push_back(files.html);
    }
    if (opt.docx) {
        files.docx = dir / "report.docx";
        fs::path tmp = dir / ".docx_tmp";
        fs::create_directories(tmp, ec);
        const bool ok = renderDocx(doc, m, cs, files.docx, tmp, error);
        fs::remove_all(tmp, ec);
        if (!ok) return false;
        files.all.push_back(files.docx);
    }
    return true;
}

}  // namespace fpe

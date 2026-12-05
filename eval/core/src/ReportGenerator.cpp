#include "eval/ReportGenerator.h"

#include <memory>
#include <sstream>

#include "eval/Errors.h"
#include "eval/ReportBuilder.h"
#include "eval/DocxReportWriter.h"
#include "eval/HtmlReportWriter.h"
#include "eval/RunStats.h"

namespace fpe {

namespace {
ChartStyle chartStyle(const Database& db, const ReportOptions& o) {
    ChartStyle style;
    style.subtitle = o.databaseLabel.empty() ? toUtf8(db.root().filename()) : o.databaseLabel;
    style.histogramBins = o.histogramBins;
    return style;
}

std::vector<ChartKind> selectedCharts(const ReportItems& it) {
    std::vector<ChartKind> kinds;
    if (it.det) kinds.push_back(ChartKind::Det);
    if (it.distribution) kinds.push_back(ChartKind::ScoreDistribution);
    if (it.errorRates) kinds.push_back(ChartKind::ErrorRates);
    if (it.roc) kinds.push_back(ChartKind::Roc);
    return kinds;
}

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
    auto row = [&](const char* name, double value) { o << name << ',' << formatDouble(value, 8) << '\n'; };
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
    row("enroll_avg_ms", s.enrollMs.mean());
    row("attempt_avg_ms", s.attemptMs.mean());
    row("match_avg_ms", s.matchMs.mean());
    row("match_genuine_avg_ms", s.matchGenuineMs.mean());
    row("match_impostor_avg_ms", s.matchImpostorMs.mean());
    row("enroll_template_avg_bytes", s.enrollSize.mean());
    row("enroll_template_max_bytes", s.enrollSize.max());
    return o.str();
}

fs::path withExtension(const fs::path& base, const char* extension) {
    fs::path p = base;
    p += extension;
    return p;
}
}  // namespace

ReportGenerator::ReportGenerator(const Database& db, const Plan& plan, const RunResult& run, const Metrics& metrics)
    : m_db(db), m_plan(plan), m_run(run), m_metrics(metrics) {}

ReportFiles ReportGenerator::generate(const ReportOptions& options) const {
    ReportFiles files;
    const fs::path dir = options.dir.empty() ? m_run.runDir / "report" : options.dir;
    std::error_code ec;
    fs::create_directories(dir / "figures", ec);
    if (ec) throw ReportError("cannot create " + toUtf8(dir));

    // 명세: 리포트에 넣은 그래프는 벡터 형식으로 별도 저장한다. 리포트(HTML/Word)를 만들면 항상 저장하고,
    // figures 옵션은 리포트 없이 그래프 파일만 원할 때 쓴다.
    if (options.figures || options.html || options.docx) saveFigures(dir, options, files);
    if (options.dataCsv) saveData(dir, files);

    // 사용자가 고른 형식의 작성기들 [기반 클래스 포인터의 목록 → 다형성]
    const ChartStyle style = chartStyle(m_db, options);
    std::vector<std::unique_ptr<ReportWriter>> writers;
    if (options.html) writers.push_back(std::make_unique<HtmlReportWriter>(m_metrics, style));
    if (options.docx) writers.push_back(std::make_unique<DocxReportWriter>(m_metrics, style));

    const ReportDocument doc = ReportBuilder(m_db, m_plan, m_run, m_metrics).build(options);
    for (const auto& writer : writers) {
        const fs::path file = dir / writer->fileName();
        writer->write(doc, file);  // 형식에 맞는 write()가 호출된다
        if (file.extension() == ".docx") files.docx = file;
        else files.html = file;
        files.all.push_back(file);
    }
    return files;
}

void ReportGenerator::saveFigures(const fs::path& dir, const ReportOptions& options, ReportFiles& files) const {
    const ChartStyle style = chartStyle(m_db, options);
    for (ChartKind kind : selectedCharts(options.items)) {
        const std::unique_ptr<Chart> chart = Chart::create(kind, m_metrics, style);
        const fs::path base = dir / "figures" / chart->fileStem();
        const fs::path svg = withExtension(base, ".svg"), pdf = withExtension(base, ".pdf"), emf = withExtension(base, ".emf");
        try {
            writeTextFile(svg, chart->toSvg());
            const std::vector<uint8_t> pdfBytes = chart->toPdf();
            writeFile(pdf, pdfBytes.data(), pdfBytes.size());
            chart->saveEmf(emf);
        } catch (const EvalError&) {
            throw ReportError("cannot write figures to " + toUtf8(dir / "figures"));
        }
        for (const fs::path& f : {svg, pdf, emf}) {
            files.figures.push_back(f);
            files.all.push_back(f);
        }
    }
}

void ReportGenerator::saveData(const fs::path& dir, ReportFiles& files) const {
    std::error_code ec;
    fs::create_directories(dir / "data", ec);
    const fs::path curve = dir / "data" / "error_curve.csv", metrics = dir / "data" / "metrics.csv";
    writeTextFile(curve, curveCsv(m_metrics));
    writeTextFile(metrics, metricsCsv(m_metrics, RunStats::from(m_plan, m_run)));
    for (const fs::path& f : {curve, metrics}) {
        files.data.push_back(f);
        files.all.push_back(f);
    }
}

}  // namespace fpe

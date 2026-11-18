// Performance report (HTML and MS-Word .docx) built from one document model, plus separately saved
// vector figures (SVG / PDF / EMF) and raw data (CSV).
#pragma once
#include <string>
#include <vector>

#include "eval/chart.h"
#include "eval/runner.h"

namespace fpe {

// Report items that can be switched on/off (specification: "성능 리포트 항목 선택").
struct ReportItems {
    bool overview = true;       // algorithm / database / rules / environment
    bool fte = true, fta = true, rej = true;
    bool eer = true, eerStar = true;
    bool zeroFmr = true, zeroFnmr = true, fmr100 = true, fmr1000 = true;
    bool enrollTime = true, matchTime = true, templateSize = true;
    bool counts = true;         // N_G, N_G,EF, ... table
    bool verdict = true;        // K-NBTC criteria (EER <= 1 %, FTE/FTA < 5 %)
    bool det = true, distribution = true, errorRates = true, roc = true;
    bool failures = true;       // failure statistics and list
    bool formulas = true;       // appendix with the definitions used
};

struct ReportOptions {
    bool html = true, docx = true;
    bool figures = true;          // save charts separately as SVG + PDF + EMF
    bool dataCsv = true;          // error curve and score lists as CSV
    ReportItems items;
    std::string title = "지문인식 알고리즘 성능 평가 리포트";
    std::string databaseLabel;    // short name for chart titles (default: DB folder name)
    int histogramBins = 100;
    size_t maxFailureRows = 200;
    fs::path dir;                 // default: <run>/report
};

struct ReportFiles {
    fs::path html, docx;
    std::vector<fs::path> figures, data, all;
};

// Timing and size statistics from the run records.
struct RunStats {
    double enrollAvgMs = 0, enrollMaxMs = 0, attemptAvgMs = 0, attemptMaxMs = 0;
    double matchAvgMs = 0, matchGenuineAvgMs = 0, matchImpostorAvgMs = 0, matchMaxMs = 0;
    double enrollTplAvg = 0, attemptTplAvg = 0;
    int enrollTplMax = 0, attemptTplMax = 0;
    size_t enrollCalls = 0, attemptCalls = 0, matchCalls = 0;
};
RunStats computeRunStats(const Plan& plan, const RunResult& run);

// The "results" table (item, value, note) shared by the report and the GUI.
std::vector<std::vector<std::string>> resultTable(const Plan& plan, const RunResult& run, const Metrics& m,
                                                  const ReportItems& items = {});

bool writeReport(const Database& db, const Plan& plan, const RunResult& run, const Metrics& m, const ReportOptions& opt,
                 ReportFiles& files, std::string* error);

}  // namespace fpe

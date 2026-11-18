// fpeval: command-line front end of the fingerprint algorithm evaluator.
//
// New evaluation:
//   fpeval --dll FpAlgo.dll --db data/FVC2002_DB3_B --itype 2 --out results [options]
// Re-execute only the failed calls of a previous evaluation (same database and plan):
//   fpeval --retry results/run_20261118_101500 [--retry-status timeout,crash,host,fail,mismatch] [options]
// Regenerate the report of a previous evaluation:
//   fpeval --load results/run_20261118_101500 [--report html,docx]
//
// Options:
//   --preset fvc|all|knbtc       plan rules preset (default: fvc)
//   --plan <file.csv>            load a saved plan / pair list instead (reproduction, partial evaluation)
//   --range <first>-<last>       partial evaluation: only comparisons first..last of the execution order (1-based)
//   --seed <n>                   random seed for random rules and execution order
//   --workers <n>                parallel algorithm processes (default 4)
//   --timeout-extract <ms>       per Enroll/Attempt call (default 15000)
//   --timeout-compare <ms>       per Compare call (default 5000)
//   --score-policy reject|round|accept
//   --templates <dir>            folder for algorithm outputs (default: <run>/templates)
//   --no-templates               do not store templates
//   --report html,docx           report formats (default: html,docx); figures (SVG/PDF/EMF) are always saved
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "eval/report.h"
#include "eval/runner.h"

#ifdef _WIN32
#include <windows.h>
#endif

using namespace fpe;

namespace {
int usage() {
    std::fprintf(stderr,
                 "usage: fpeval --dll <dll> --db <folder> --itype <n> --out <folder> [--preset fvc|all|knbtc]\n"
                 "              [--plan <csv>] [--range a-b] [--seed <n>] [--workers <n>] [--timeout-extract <ms>]\n"
                 "              [--timeout-compare <ms>] [--score-policy reject|round|accept]\n"
                 "              [--templates <dir>] [--no-templates] [--report html,docx]\n"
                 "       fpeval --retry <run folder> [--retry-status timeout,crash,host,fail,mismatch] [--workers <n>] ...\n"
                 "       fpeval --load <run folder> [--report html,docx]\n");
    return 2;
}

const char* phaseName(Progress::Phase p) {
    switch (p) {
        case Progress::Phase::Preparing: return "prepare";
        case Progress::Phase::Extracting: return "extract";
        case Progress::Phase::Comparing: return "compare";
        case Progress::Phase::Finishing: return "finish";
        case Progress::Phase::Done: return "done";
    }
    return "";
}

std::vector<CallStatus> parseStatuses(const std::string& list) {
    std::vector<CallStatus> out;
    auto has = [&](const char* k) { return list.find(k) != std::string::npos; };
    if (has("timeout")) out.push_back(CallStatus::Timeout);
    if (has("crash")) out.push_back(CallStatus::Crash);
    if (has("host")) out.push_back(CallStatus::HostError);
    if (has("fail")) out.push_back(CallStatus::Fail);
    if (has("mismatch")) out.push_back(CallStatus::Mismatch);
    if (has("read")) out.push_back(CallStatus::ReadError);
    return out;
}

std::string pct(double v) { return std::isnan(v) ? std::string("N/A") : formatDouble(100 * v, 3) + "%"; }

void printSummary(const Metrics& m) {
    std::printf("FTE %s  FTA %s  REJg %s  REJi %s\n", pct(m.fte).c_str(), pct(m.fta).c_str(), pct(m.rejGenuine).c_str(),
                pct(m.rejImpostor).c_str());
    std::printf("EER %s [%s, %s]  EER* %s\n", pct(m.eer.eer).c_str(), pct(m.eer.low).c_str(), pct(m.eer.high).c_str(),
                pct(m.eerStar.eer).c_str());
    std::printf("FMR100 %s  FMR1000 %s  ZeroFMR %s  ZeroFNMR %s\n", pct(m.fmr100.value).c_str(), pct(m.fmr1000.value).c_str(),
                pct(m.zeroFmr.value).c_str(), pct(m.zeroFnmr.value).c_str());
}

int report(const Database& db, const Plan& plan, const RunResult& res, const std::string& formats) {
    const Metrics m = res.metrics(plan);
    printSummary(m);
    ReportOptions ro;
    ro.html = formats.find("html") != std::string::npos;
    ro.docx = formats.find("docx") != std::string::npos;
    ReportFiles files;
    std::string err;
    if (!writeReport(db, plan, res, m, ro, files, &err)) {
        std::fprintf(stderr, "report: %s\n", err.c_str());
        return 1;
    }
    std::printf("run      : %s\n", toUtf8(res.runDir).c_str());
    for (const auto& f : files.all) std::printf("report   : %s\n", toUtf8(f).c_str());
    return 0;
}

RunResult execute(Evaluation& ev) {
    return ev.run(
        [](const Progress& p) {
            if (p.phase == Progress::Phase::Done) {
                std::printf("\n");
                return;
            }
            std::printf("\r%-8s %6zu/%-6zu  ok %zu  fail %zu (timeout %zu, crash %zu, mismatch %zu)  %.1f/s  eta %.0fs   ",
                        phaseName(p.phase), p.done, p.total, p.ok, p.failed, p.timeouts, p.crashes, p.mismatches, p.perSecond,
                        p.etaSec < 0 ? 0 : p.etaSec);
            std::fflush(stdout);
        },
        [](const LogEvent& e) {
            if (e.level != LogEvent::Level::Info)
                std::printf("\n%s %s\n", e.level == LogEvent::Level::Error ? "ERROR" : "warn ", e.text.c_str());
        });
}
}  // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** wargv) {
    SetConsoleOutputCP(CP_UTF8);
    std::vector<std::string> args;
    for (int i = 0; i < argc; ++i) args.push_back(wideToUtf8(wargv[i]));
#else
int main(int argc, char** argv) {
    std::vector<std::string> args(argv, argv + argc);
#endif
    RunConfig cfg;
    std::string dbDir, planFile, preset = "fvc", reportFormats = "html,docx", range, retryDir, loadDir;
    std::string retryStatus = "timeout,crash,host";
    uint64_t seed = 20261118;
    bool seedGiven = false, workersGiven = false, extractGiven = false, compareGiven = false;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= args.size()) {
                std::fprintf(stderr, "missing value for %s\n", a.c_str());
                std::exit(2);
            }
            return args[++i];
        };
        if (a == "--dll") cfg.dll = toPath(next());
        else if (a == "--db") dbDir = next();
        else if (a == "--itype") cfg.iType = std::stoi(next());
        else if (a == "--out") cfg.outputDir = toPath(next());
        else if (a == "--preset") preset = next();
        else if (a == "--plan") planFile = next();
        else if (a == "--range") range = next();
        else if (a == "--seed") seed = std::stoull(next()), seedGiven = true;
        else if (a == "--workers") cfg.workers = std::stoi(next()), workersGiven = true;
        else if (a == "--timeout-extract") cfg.extractTimeoutMs = std::stoi(next()), extractGiven = true;
        else if (a == "--timeout-compare") cfg.compareTimeoutMs = std::stoi(next()), compareGiven = true;
        else if (a == "--templates") cfg.templateDir = toPath(next());
        else if (a == "--no-templates") cfg.saveTemplates = false;
        else if (a == "--report") reportFormats = next();
        else if (a == "--retry") retryDir = next();
        else if (a == "--retry-status") retryStatus = next();
        else if (a == "--load") loadDir = next();
        else if (a == "--score-policy") {
            std::string v = next();
            cfg.scorePolicy = v == "round" ? ScorePolicy::RoundTo3 : v == "accept" ? ScorePolicy::AcceptAsIs : ScorePolicy::RejectExtraDecimals;
        } else return usage();
    }
    std::string err;

    // ---- report of a previous run
    if (!loadDir.empty() || !retryDir.empty()) {
        auto db = std::make_shared<Database>();
        auto plan = std::make_shared<Plan>();
        auto prev = std::make_shared<RunResult>();
        const std::string dir = loadDir.empty() ? retryDir : loadDir;
        if (!loadRun(toPath(dir), *db, *plan, *prev, &err, dbDir.empty() ? fs::path() : toPath(dbDir))) {
            std::fprintf(stderr, "load: %s\n", err.c_str());
            return 1;
        }
        if (!loadDir.empty()) return report(*db, *plan, *prev, reportFormats);

        // ---- retry: same algorithm, database and plan; settings may be overridden
        RunConfig rc = prev->config;
        if (!cfg.dll.empty()) rc.dll = cfg.dll;
        if (workersGiven) rc.workers = cfg.workers;
        if (extractGiven) rc.extractTimeoutMs = cfg.extractTimeoutMs;
        if (compareGiven) rc.compareTimeoutMs = cfg.compareTimeoutMs;
        if (!cfg.outputDir.empty()) rc.outputDir = cfg.outputDir;
        Evaluation ev(*db, *plan, rc);
        ev.setRetry(prev, parseStatuses(retryStatus));
        std::printf("retry    : %s (re-executing %s)\n", dir.c_str(), retryStatus.c_str());
        RunResult res = execute(ev);
        if (!res.error.empty()) {
            std::fprintf(stderr, "error: %s\n", res.error.c_str());
            return 1;
        }
        return report(*db, *plan, res, reportFormats) ? 1 : (res.cancelled ? 3 : 0);
    }

    // ---- new evaluation
    if (cfg.dll.empty() || dbDir.empty() || cfg.outputDir.empty()) return usage();
    const SensorProfile* sp = findSensor(cfg.iType);
    if (!sp) {
        std::fprintf(stderr, "unknown iType %d\n", cfg.iType);
        return 2;
    }
    cfg.imageWidth = sp->width;
    cfg.imageHeight = sp->height;

    Database db;
    if (!db.scan(toPath(dbDir), NamingScheme::Auto, &err)) {
        std::fprintf(stderr, "database: %s\n", err.c_str());
        return 1;
    }
    if (size_t dup = db.computeContentHashes())
        std::printf("database : %zu image(s) duplicate another image's content; such pairs are not compared\n", dup);
    Plan plan;
    if (!planFile.empty()) {
        if (!loadPlan(db, toPath(planFile), plan, &err, seedGiven, seed)) {
            std::fprintf(stderr, "plan: %s\n", err.c_str());
            return 1;
        }
    } else {
        PlanRules r = presetRules(preset == "all"     ? PlanPreset::AllPairs
                                  : preset == "knbtc" ? PlanPreset::KnbtcLike
                                                      : PlanPreset::FvcProtocol);
        r.seed = seed;
        plan = generatePlan(db, r);
    }
    if (!range.empty()) {
        const auto dash = range.find('-');
        if (dash == std::string::npos) return usage();
        plan = slicePlan(plan, db.samples().size(), std::stoull(range.substr(0, dash)), std::stoull(range.substr(dash + 1)));
    }
    std::printf("database : %s (%s)\n", dbDir.c_str(), db.summary().c_str());
    std::printf("plan     : %s\n           %zu genuine + %zu impostor comparisons, %zu enroll + %zu attempt templates\n",
                plan.rulesText.c_str(), plan.genuineCount(), plan.impostorCount(), plan.enrollSamples.size(), plan.probeSamples.size());

    auto issues = Evaluation::preflight(db, plan, cfg);
    if (!issues.empty()) {
        for (auto& s : issues) std::fprintf(stderr, "preflight: %s\n", s.c_str());
        return 1;
    }
    Evaluation ev(db, plan, cfg);
    RunResult res = execute(ev);
    if (!res.error.empty()) {
        std::fprintf(stderr, "error: %s\n", res.error.c_str());
        return 1;
    }
    return report(db, plan, res, reportFormats) ? 1 : (res.cancelled ? 3 : 0);
}

// fpeval: 지문인식 알고리즘 평가 프로그램의 명령줄 버전.
//
// 새 평가:
//   FpEvalCli --dll FpAlgo.dll --db data/FVC2002_DB3_B --itype 2 --out results [옵션]
// 지난 평가에서 실패한 호출만 다시 실행 (같은 DB와 계획):
//   FpEvalCli --retry results/run_20261118_101500 [--retry-status timeout,crash,host,fail,mismatch] [옵션]
// 지난 평가의 리포트 다시 만들기:
//   FpEvalCli --load results/run_20261118_101500 [--report html,docx]
//
// 옵션:
//   --preset fvc|all|knbtc       시험 규칙 묶음 (기본 fvc)
//   --plan <file.csv>            저장한 계획 / 비교쌍 목록 사용 (재현, 부분 평가)
//   --range <처음>-<끝>          부분 평가: 실행 순서로 처음..끝 번째 비교만 (1부터)
//   --seed <n>                   무작위 규칙과 실행 순서의 seed
//   --workers <n>                병렬 알고리즘 프로세스 수 (기본 4)
//   --timeout-extract <ms>       Enroll/Attempt 한 번의 제한 시간 (기본 15000)
//   --timeout-compare <ms>       Compare 한 번의 제한 시간 (기본 5000)
//   --score-policy reject|round|accept
//   --templates <dir>            알고리즘 생성물 폴더 (기본 <run>/templates)
//   --no-templates               템플릿을 저장하지 않음
//   --report html,docx           리포트 형식 (그래프 SVG/PDF/EMF는 항상 저장)
//
// 종료 코드: 0 완료, 1 오류, 2 사용법 오류, 3 중단됨
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <memory>

#include "CommandLine.h"
#include "eval/Errors.h"
#include "eval/Evaluation.h"
#include "eval/Image.h"
#include "eval/PlanFile.h"
#include "eval/PlanGenerator.h"
#include "eval/ReportGenerator.h"
#include "eval/RunFolder.h"

using namespace fpe;

namespace {
std::string percent(double v) { return std::isnan(v) ? std::string("N/A") : formatDouble(100 * v, 3) + "%"; }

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

void printSummary(const Metrics& m) {
    std::printf("FTE %s  FTA %s  REJg %s  REJi %s\n", percent(m.fte).c_str(), percent(m.fta).c_str(), percent(m.rejGenuine).c_str(),
                percent(m.rejImpostor).c_str());
    std::printf("EER %s [%s, %s]  EER* %s\n", percent(m.eer.eer).c_str(), percent(m.eer.low).c_str(), percent(m.eer.high).c_str(),
                percent(m.eerStar.eer).c_str());
    std::printf("FMR100 %s  FMR1000 %s  ZeroFMR %s  ZeroFNMR %s\n", percent(m.fmr100.value).c_str(), percent(m.fmr1000.value).c_str(),
                percent(m.zeroFmr.value).c_str(), percent(m.zeroFnmr.value).c_str());
}

// 지표 요약을 출력하고 리포트를 만든다. 실패하면 1.
int writeReport(const Database& db, const Plan& plan, const RunResult& run, const std::string& formats) {
    const Metrics m = run.metrics(plan);
    printSummary(m);
    ReportOptions options;
    options.html = formats.find("html") != std::string::npos;
    options.docx = formats.find("docx") != std::string::npos;
    try {
        const ReportFiles files = ReportGenerator(db, plan, run, m).generate(options);
        std::printf("run      : %s\n", toUtf8(run.runDir).c_str());
        for (const fs::path& f : files.all) std::printf("report   : %s\n", toUtf8(f).c_str());
        return 0;
    } catch (const EvalError& e) {
        std::fprintf(stderr, "report: %s\n", e.what());
        return 1;
    }
}

// 평가를 실행하며 진행 상황을 한 줄에 덮어 쓴다
RunResult execute(Evaluation& evaluation) {
    return evaluation.run(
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

int finishedCode(const RunResult& run, int reportCode) { return reportCode ? 1 : (run.cancelled ? 3 : 0); }

// ------------------------------------------------------------------ 새 평가
int runNew(CommandLine& cmd) {
    RunConfig& config = cmd.config;
    const SensorProfile* sensor = SensorProfile::find(config.iType);
    if (!sensor) {
        std::fprintf(stderr, "unknown iType %d\n", config.iType);
        return 2;
    }
    config.imageWidth = sensor->width;
    config.imageHeight = sensor->height;

    Database db;
    db.scan(toPath(cmd.database), NamingScheme::Auto);
    if (const size_t duplicates = db.computeContentHashes())
        std::printf("database : %zu image(s) duplicate another image's content; such pairs are not compared\n", duplicates);

    Plan plan;
    if (!cmd.planFile.empty()) {
        plan = PlanFile::load(db, toPath(cmd.planFile), cmd.seedGiven, cmd.seed);
    } else {
        const PlanRules::Preset preset = cmd.preset == "all"     ? PlanRules::Preset::AllPairs
                                         : cmd.preset == "knbtc" ? PlanRules::Preset::KnbtcLike
                                                                 : PlanRules::Preset::FvcProtocol;
        PlanRules rules = PlanRules::preset(preset);
        rules.seed = cmd.seed;
        plan = PlanGenerator(db, rules).generate();
    }
    if (!cmd.range.empty()) {
        const size_t dash = cmd.range.find('-');
        if (dash == std::string::npos) throw UsageError("--range needs <first>-<last>");
        try {
            const size_t first = static_cast<size_t>(std::stoull(cmd.range.substr(0, dash)));
            const size_t last = static_cast<size_t>(std::stoull(cmd.range.substr(dash + 1)));
            plan = plan.slice(first, last, db.samples().size());
        } catch (const std::logic_error&) {  // stoull: 숫자가 아님
            throw UsageError("--range needs <first>-<last>");
        }
    }
    std::printf("database : %s (%s)\n", cmd.database.c_str(), db.summary().c_str());
    std::printf("plan     : %s\n           %zu genuine + %zu impostor comparisons, %zu enroll + %zu attempt templates\n",
                plan.rulesText.c_str(), plan.genuineCount(), plan.impostorCount(), plan.enrollSamples.size(), plan.probeSamples.size());

    const std::vector<std::string> issues = Evaluation::preflight(db, plan, config);
    if (!issues.empty()) {
        for (const std::string& issue : issues) std::fprintf(stderr, "preflight: %s\n", issue.c_str());
        return 1;
    }
    Evaluation evaluation(db, plan, config);
    const RunResult run = execute(evaluation);
    return finishedCode(run, writeReport(db, plan, run, cmd.reportFormats));
}

// ------------------------------------------------------------------ 재수행 / 리포트 다시 만들기
int runFromFolder(const CommandLine& cmd) {
    LoadedRun previous;
    try {
        previous = RunFolder::load(toPath(cmd.runFolder), cmd.database.empty() ? fs::path() : toPath(cmd.database));
    } catch (const EvalError& e) {
        std::fprintf(stderr, "load: %s\n", e.what());
        return 1;
    }
    if (cmd.mode == CommandLine::Mode::LoadReport) return writeReport(*previous.db, *previous.plan, *previous.result, cmd.reportFormats);

    // 재수행: 같은 알고리즘·DB·계획. 일부 설정은 바꿀 수 있다.
    RunConfig config = previous.result->config;
    if (!cmd.config.dll.empty()) config.dll = cmd.config.dll;
    if (cmd.workersGiven) config.workers = cmd.config.workers;
    if (cmd.extractTimeoutGiven) config.extractTimeoutMs = cmd.config.extractTimeoutMs;
    if (cmd.compareTimeoutGiven) config.compareTimeoutMs = cmd.config.compareTimeoutMs;
    if (!cmd.config.outputDir.empty()) config.outputDir = cmd.config.outputDir;
    Evaluation evaluation(*previous.db, *previous.plan, config);
    evaluation.setRetry(previous.result, cmd.retryStatusList());
    std::printf("retry    : %s (re-executing %s)\n", cmd.runFolder.c_str(), cmd.retryStatuses.c_str());
    const RunResult run = execute(evaluation);
    return finishedCode(run, writeReport(*previous.db, *previous.plan, run, cmd.reportFormats));
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    std::vector<std::string> args;
    for (int i = 0; i < argc; ++i) args.push_back(wideToUtf8(argv[i]));

    // [예외 처리] 종류별로 다른 메시지를 출력한다. 파생 클래스를 먼저, 기반 클래스(EvalError)를 마지막에 잡는다.
    try {
        CommandLine cmd = CommandLine::parse(args);
        return cmd.mode == CommandLine::Mode::NewRun ? runNew(cmd) : runFromFolder(cmd);
    } catch (const UsageError&) {
        std::fprintf(stderr, "%s", CommandLine::usage());
        return 2;
    } catch (const DatabaseError& e) {
        std::fprintf(stderr, "database: %s\n", e.what());
        return 1;
    } catch (const PlanError& e) {
        std::fprintf(stderr, "plan: %s\n", e.what());
        return 1;
    } catch (const EvalError& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}

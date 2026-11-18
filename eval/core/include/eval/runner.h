// Executes a test plan against an algorithm DLL with N isolated workers.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "eval/database.h"
#include "eval/metrics.h"
#include "eval/plan.h"
#include "eval/worker.h"

namespace fpe {

// How scores with more than 3 decimal places are treated (K-NBTC: such a score is a comparison rejection).
enum class ScorePolicy { RejectExtraDecimals, RoundTo3, AcceptAsIs };
const char* toString(ScorePolicy p);

struct RunConfig {
    fs::path dll;
    int iType = 1;
    int imageWidth = 0, imageHeight = 0;  // from the sensor profile (RAW files need it)
    int workers = 4;
    int extractTimeoutMs = 15000;
    int compareTimeoutMs = 5000;
    ScorePolicy scorePolicy = ScorePolicy::RejectExtraDecimals;
    MetricOptions metricOptions;
    fs::path outputDir;     // evaluation outputs (logs, plan copy, report); a run_<timestamp> folder is created inside
    fs::path templateDir;   // algorithm outputs (templates); empty = <run>/templates
    bool saveTemplates = true;
};

struct ExtractRecord {
    int sample = -1;
    bool enroll = true;
    CallStatus status = CallStatus::Skipped;
    int ret = 0, size = 0, errorCode = 0;
    std::string message, detail;
    double algoMs = 0, wallMs = 0;
    uint32_t flags = 0;
    int worker = -1;
    bool done = false;
    bool reused = false;  // taken over from the previous run (retry mode)
};

struct CompareRecord {
    int planIndex = -1;  // index into Plan::comparisons (execution order)
    CallStatus status = CallStatus::Skipped;
    AttemptOutcome outcome = AttemptOutcome::MatchFailure;
    int ret = 0, errorCode = 0;
    double score = 0, rawScore = 0;
    std::string message, detail;
    double algoMs = 0, wallMs = 0;
    uint32_t flags = 0;
    int worker = -1;
    bool done = false;
    bool reused = false;
};

struct RunResult {
    RunConfig config;
    fs::path runDir, templateDir;
    std::string dllSha256, hostInfo, startedAt, finishedAt, error;
    int dllBits = 0;
    double elapsedSec = 0;
    bool cancelled = false, completed = false;
    int workerRestarts = 0;
    std::string parentRun;  // retry runs: the run whose failures were re-executed
    std::vector<ExtractRecord> enrolls;    // indexed by sample (only planned ones are used)
    std::vector<ExtractRecord> attempts;   // indexed by sample
    std::vector<CompareRecord> compares;   // indexed like Plan::comparisons

    // metric input built from the records (cancelled runs: completed comparisons only)
    std::vector<ScoredAttempt> scoredAttempts(const Plan& plan) const;
    Metrics metrics(const Plan& plan) const;
};

struct Progress {
    enum class Phase { Preparing, Extracting, Comparing, Finishing, Done } phase = Phase::Preparing;
    size_t done = 0, total = 0;            // within the phase
    size_t overallDone = 0, overallTotal = 0;
    size_t ok = 0, failed = 0, timeouts = 0, crashes = 0, mismatches = 0;
    double elapsedSec = 0, etaSec = -1, perSecond = 0;
    int workersAlive = 0;
};

struct LogEvent {
    enum class Level { Info, Warning, Error } level = Level::Info;
    std::string text;
};

class Evaluation {
public:
    using ProgressFn = std::function<void(const Progress&)>;
    using LogFn = std::function<void(const LogEvent&)>;

    Evaluation(const Database& db, const Plan& plan, RunConfig cfg);
    // Blocking. Call from a background thread; progress/log callbacks are invoked from worker threads.
    RunResult run(ProgressFn onProgress = {}, LogFn onLog = {});
    void cancel() { cancel_.cancel(); }  // thread-safe; kills running algorithm processes immediately

    // Retry mode: re-execute only the calls of `previous` (same database and plan) whose status is in `statuses`
    // (plus calls that never ran); everything else, including successful templates, is taken over.
    void setRetry(std::shared_ptr<const RunResult> previous, std::vector<CallStatus> statuses);

    // Checks before a run: DLL bitness/exports, host executable, image readability and size. Returns problems.
    static std::vector<std::string> preflight(const Database& db, const Plan& plan, const RunConfig& cfg,
                                              int* dllBits = nullptr);

private:
    const Database& db_;
    const Plan& plan_;
    RunConfig cfg_;
    CancelToken cancel_;
    std::shared_ptr<const RunResult> previous_;
    std::vector<CallStatus> retryStatuses_;
};

CallStatus callStatusFromString(const std::string& s);

// Loads a finished (or cancelled) run from its folder: run.ini, plan.csv and the logs. The database is rescanned from
// the path recorded in run.ini (or `dbOverride` when it moved).
bool loadRun(const fs::path& runDir, Database& db, Plan& plan, RunResult& result, std::string* error,
             const fs::path& dbOverride = {});

}  // namespace fpe

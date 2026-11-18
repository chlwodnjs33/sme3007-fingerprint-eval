#include "eval/runner.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <fstream>
#include <memory>
#include <sstream>
#include <thread>

#include "eval/protocol.h"

namespace fpe {

const char* toString(ScorePolicy p) {
    switch (p) {
        case ScorePolicy::RejectExtraDecimals: return "reject scores with more than 3 decimals (K-NBTC)";
        case ScorePolicy::RoundTo3: return "round scores to 3 decimals";
        case ScorePolicy::AcceptAsIs: return "accept scores as returned";
    }
    return "?";
}

// ------------------------------------------------------------------------------------------- RunResult
std::vector<ScoredAttempt> RunResult::scoredAttempts(const Plan& plan) const {
    std::vector<ScoredAttempt> out;
    out.reserve(compares.size());
    for (size_t i = 0; i < compares.size() && i < plan.comparisons.size(); ++i) {
        const CompareRecord& r = compares[i];
        if (!r.done) continue;
        out.push_back({plan.comparisons[i].genuine, r.outcome, r.score});
    }
    return out;
}

Metrics RunResult::metrics(const Plan& plan) const {
    size_t nE = 0, nEF = 0, nP = 0, nPF = 0;
    for (int s : plan.enrollSamples)
        if (enrolls[s].done) ++nE, nEF += enrolls[s].status != CallStatus::Ok;
    for (int s : plan.probeSamples)
        if (attempts[s].done) ++nP, nPF += attempts[s].status != CallStatus::Ok;
    return computeMetrics(scoredAttempts(plan), nE, nEF, nP, nPF, config.metricOptions);
}

// ------------------------------------------------------------------------------------------- helpers
namespace {

std::string safeFileName(const std::string& id) {
    std::string s = id;
    for (char& c : s)
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = '_';
    return s;
}

// Thread-safe CSV/text log writer (one line per event, flushed immediately so a crash keeps the log).
class LineLog {
public:
    bool open(const fs::path& p, const std::string& header) {
        f_.open(p, std::ios::binary | std::ios::trunc);
        if (!f_) return false;
        static const char bom[] = "\xEF\xBB\xBF";  // Excel opens UTF-8 CSV correctly with a BOM
        f_ << bom << header << '\n';
        f_.flush();
        return true;
    }
    void line(const std::string& s) {
        std::lock_guard<std::mutex> g(m_);
        if (!f_) return;
        f_ << s << '\n';
        f_.flush();
    }

private:
    std::ofstream f_;
    std::mutex m_;
};

fs::path uniqueRunDir(const fs::path& base) {
    std::error_code ec;
    fs::path d = base / ("run_" + nowCompact());
    for (int k = 2; fs::exists(d, ec); ++k) d = base / ("run_" + nowCompact() + "_" + std::to_string(k));
    return d;
}

struct Counters {
    std::atomic<size_t> done{0}, ok{0}, failed{0}, timeouts{0}, crashes{0}, mismatches{0};
    void count(CallStatus s) {
        ++done;
        switch (s) {
            case CallStatus::Ok: ++ok; break;
            case CallStatus::Timeout: ++timeouts, ++failed; break;
            case CallStatus::Crash: ++crashes, ++failed; break;
            case CallStatus::Mismatch: ++mismatches, ++failed; break;
            case CallStatus::Cancelled: break;
            default: ++failed; break;
        }
    }
};
}  // namespace

Evaluation::Evaluation(const Database& db, const Plan& plan, RunConfig cfg) : db_(db), plan_(plan), cfg_(std::move(cfg)) {}

void Evaluation::setRetry(std::shared_ptr<const RunResult> previous, std::vector<CallStatus> statuses) {
    previous_ = std::move(previous);
    retryStatuses_ = std::move(statuses);
}

CallStatus callStatusFromString(const std::string& s) {
    for (CallStatus c : {CallStatus::Ok, CallStatus::Fail, CallStatus::Mismatch, CallStatus::Timeout, CallStatus::Crash,
                         CallStatus::ReadError, CallStatus::Skipped, CallStatus::Cancelled, CallStatus::HostError})
        if (s == toString(c)) return c;
    return CallStatus::HostError;
}

namespace {
const char* outcomeCode(AttemptOutcome o) {
    switch (o) {
        case AttemptOutcome::Ok: return "OK";
        case AttemptOutcome::EnrollFailure: return "EF";
        case AttemptOutcome::ProbeFailure: return "AF";
        case AttemptOutcome::MatchFailure: return "MF";
    }
    return "MF";
}
AttemptOutcome outcomeFromCode(const std::string& s) {
    if (s == "OK") return AttemptOutcome::Ok;
    if (s == "EF") return AttemptOutcome::EnrollFailure;
    if (s == "AF") return AttemptOutcome::ProbeFailure;
    return AttemptOutcome::MatchFailure;
}

const char* policyKey(ScorePolicy p) {
    return p == ScorePolicy::RoundTo3 ? "round" : p == ScorePolicy::AcceptAsIs ? "accept" : "reject";
}

// run.ini: everything needed to reload the run and its report later
void writeRunIni(const fs::path& file, const RunResult& R, const Database& db, const Plan& plan, const char* state) {
    const RunConfig& c = R.config;
    std::ostringstream o;
    o << "# fpeval run description\n";
    auto kv = [&](const char* k, const std::string& v) { o << k << '=' << v << '\n'; };
    kv("state", state);
    kv("dll", toUtf8(c.dll));
    kv("dll_sha256", R.dllSha256);
    kv("dll_bits", std::to_string(R.dllBits));
    kv("host_info", R.hostInfo);
    kv("itype", std::to_string(c.iType));
    kv("image_size", std::to_string(c.imageWidth) + "x" + std::to_string(c.imageHeight));
    kv("database", toUtf8(db.root()));
    kv("naming", std::to_string(static_cast<int>(db.scheme())));
    kv("plan_rules", plan.rulesText);
    kv("plan_seed", std::to_string(plan.seed));
    kv("workers", std::to_string(c.workers));
    kv("extract_timeout_ms", std::to_string(c.extractTimeoutMs));
    kv("compare_timeout_ms", std::to_string(c.compareTimeoutMs));
    kv("score_policy", policyKey(c.scorePolicy));
    kv("eer_method", c.metricOptions.eerMethod == MetricOptions::EerMethod::FvcEstimate ? "fvc" : "interpolated");
    kv("probe_failure", c.metricOptions.probeFailure == MetricOptions::ProbeFailure::AsEnrollFailure ? "EF" : "MF");
    kv("output_dir", toUtf8(c.outputDir));
    kv("template_dir", toUtf8(R.templateDir));
    kv("save_templates", c.saveTemplates ? "1" : "0");
    kv("parent_run", R.parentRun);
    kv("started_at", R.startedAt);
    kv("finished_at", R.finishedAt);
    kv("elapsed_sec", formatDouble(R.elapsedSec, 3));
    kv("cancelled", R.cancelled ? "1" : "0");
    kv("worker_restarts", std::to_string(R.workerRestarts));
    writeTextFile(file, o.str());
}
}  // namespace

std::vector<std::string> Evaluation::preflight(const Database& db, const Plan& plan, const RunConfig& cfg, int* bitsOut) {
    std::vector<std::string> issues;
    std::string err;
    std::error_code ec;
    if (cfg.dll.empty() || !fs::exists(cfg.dll, ec)) issues.push_back("algorithm DLL not found: " + toUtf8(cfg.dll));
    else {
        int bits = dllPointerBits(cfg.dll, &err);
        if (bitsOut) *bitsOut = bits;
        if (!bits) issues.push_back("invalid DLL: " + err);
        else if (findHostExecutable(bits, &err).empty()) issues.push_back(err);
        auto ex = dllExports(cfg.dll);
        for (const char* f : {"KISA_Enroll", "KISA_Attempt", "KISA_Compare"}) {
            bool found = false;
            for (const auto& e : ex)
                if (e == f || e.rfind(std::string("_") + f + "@", 0) == 0 || e.rfind(std::string(f) + "@", 0) == 0) found = true;
            if (!found) issues.push_back(std::string("DLL does not export ") + f);
        }
    }
    if (cfg.imageWidth <= 0 || cfg.imageHeight <= 0) issues.push_back("unknown image size for iType " + std::to_string(cfg.iType));
    if (plan.comparisons.empty()) issues.push_back("the test plan has no comparisons");
    if (cfg.workers < 1 || cfg.workers > 64) issues.push_back("number of parallel workers must be 1..64");
    if (cfg.outputDir.empty()) issues.push_back("no output folder selected");

    // image readability / size (check every planned image once)
    std::vector<char> need(db.samples().size(), 0);
    for (int s : plan.enrollSamples) need[s] = 1;
    for (int s : plan.probeSamples) need[s] = 1;
    int bad = 0;
    for (size_t i = 0; i < need.size(); ++i) {
        if (!need[i]) continue;
        GrayImage img;
        std::string e;
        if (!loadImage(db.samples()[i].path, img, &e, cfg.imageWidth, cfg.imageHeight)) {
            if (bad++ < 5) issues.push_back("cannot read " + db.samples()[i].id + ": " + e);
        } else if (img.width != cfg.imageWidth || img.height != cfg.imageHeight) {
            if (bad++ < 5)
                issues.push_back(db.samples()[i].id + " is " + std::to_string(img.width) + "x" + std::to_string(img.height) +
                                 " but iType " + std::to_string(cfg.iType) + " expects " + std::to_string(cfg.imageWidth) +
                                 "x" + std::to_string(cfg.imageHeight));
        }
    }
    if (bad > 5) issues.push_back("... " + std::to_string(bad - 5) + " more image problems");
    return issues;
}

RunResult Evaluation::run(ProgressFn onProgress, LogFn onLog) {
    RunResult R;
    R.config = cfg_;
    R.startedAt = nowIso();
    cancel_.reset();
    const double t0 = monotonicMs();
    const auto& S = db_.samples();
    const size_t nS = S.size();
    std::mutex cbMutex;
    auto log = [&](LogEvent::Level lv, const std::string& t) {
        if (onLog) {
            std::lock_guard<std::mutex> g(cbMutex);
            onLog({lv, t});
        }
    };

    // ---- output folders and logs
    std::error_code ec;
    R.runDir = uniqueRunDir(cfg_.outputDir);
    const std::string runName = toUtf8(R.runDir.filename());
    R.templateDir = cfg_.templateDir.empty() ? R.runDir / "templates" : cfg_.templateDir / runName;
    fs::create_directories(R.runDir / "logs", ec);
    if (cfg_.saveTemplates) {
        fs::create_directories(R.templateDir / "enroll", ec);
        fs::create_directories(R.templateDir / "attempt", ec);
    }
    LineLog extractLog, compareLog, eventLog;
    if (!extractLog.open(R.runDir / "logs" / "extract.csv",
                         "time,function,sample,status,return,size,error_code,error_message,algo_ms,wall_ms,flags,detail,worker,source") ||
        !compareLog.open(R.runDir / "logs" / "compare.csv",
                         "order,kind,enroll,probe,status,outcome,return,score,raw_score,error_code,error_message,algo_ms,wall_ms,flags,detail,worker,source") ||
        !eventLog.open(R.runDir / "logs" / "events.log", "# fpeval event log")) {
        R.error = "cannot create log files in " + toUtf8(R.runDir);
        return R;
    }
    auto event = [&](LogEvent::Level lv, const std::string& t) {
        eventLog.line(nowIso() + (lv == LogEvent::Level::Error ? " [ERROR] " : lv == LogEvent::Level::Warning ? " [WARN] " : " [INFO] ") + t);
        log(lv, t);
    };
    std::string perr;
    savePlan(plan_, db_, R.runDir / "plan.csv", &perr);

    // ---- algorithm host
    R.dllBits = dllPointerBits(cfg_.dll, &perr);
    R.dllSha256 = sha256File(cfg_.dll);
    const fs::path hostExe = R.dllBits ? findHostExecutable(R.dllBits, &perr) : fs::path();
    if (hostExe.empty()) {
        R.error = perr;
        event(LogEvent::Level::Error, perr);
        return R;
    }
    event(LogEvent::Level::Info, "algorithm " + toUtf8(cfg_.dll) + " (" + std::to_string(R.dllBits) + "-bit, sha256 " + R.dllSha256 + ")");
    event(LogEvent::Level::Info, "database " + toUtf8(db_.root()) + ": " + db_.summary());
    event(LogEvent::Level::Info, "plan " + plan_.rulesText + " -> " + std::to_string(plan_.genuineCount()) + " genuine, " +
                                     std::to_string(plan_.impostorCount()) + " impostor comparisons");

    const int nW = std::max(1, cfg_.workers);
    std::vector<std::unique_ptr<AlgoWorker>> workers;
    for (int i = 0; i < nW; ++i) workers.push_back(std::make_unique<AlgoWorker>(hostExe, cfg_.dll, i, &cancel_));
    {
        std::string e;
        if (!workers[0]->start(&e)) {
            R.error = e;
            event(LogEvent::Level::Error, e);
            return R;
        }
        R.hostInfo = workers[0]->hostInfo();
        event(LogEvent::Level::Info, "worker 0 ready: " + R.hostInfo);
    }
    writeRunIni(R.runDir / "run.ini", R, db_, plan_, "running");

    R.enrolls.assign(nS, {});
    R.attempts.assign(nS, {});
    R.compares.assign(plan_.comparisons.size(), {});
    std::vector<std::vector<uint8_t>> enrollTpl(nS), attemptTpl(nS);

    // ---- retry mode
    const RunResult* prev = previous_.get();
    if (prev && (prev->enrolls.size() != nS || prev->compares.size() != plan_.comparisons.size())) prev = nullptr;
    auto inRetry = [&](CallStatus st) {
        return std::find(retryStatuses_.begin(), retryStatuses_.end(), st) != retryStatuses_.end();
    };
    if (prev) {
        R.parentRun = toUtf8(prev->runDir);
        std::string st;
        for (CallStatus c : retryStatuses_) st += (st.empty() ? "" : ", ") + std::string(toString(c));
        event(LogEvent::Level::Info, "retry of " + R.parentRun + " (re-executing: " + (st.empty() ? "unfinished calls only" : st) + ")");
    }

    auto logExtract = [&](const ExtractRecord& rec) {
        std::ostringstream l;
        l << nowIso() << ',' << (rec.enroll ? "KISA_Enroll" : "KISA_Attempt") << ',' << csvEscape(S[rec.sample].id) << ','
          << toString(rec.status) << ',' << rec.ret << ',' << rec.size << ',' << rec.errorCode << ',' << csvEscape(rec.message) << ','
          << formatDouble(rec.algoMs, 3) << ',' << formatDouble(rec.wallMs, 3) << ',' << rec.flags << ',' << csvEscape(rec.detail)
          << ',' << rec.worker << ',' << (rec.reused ? "reused" : "run");
        extractLog.line(l.str());
    };
    auto logCompare = [&](const CompareRecord& rec) {
        const Comparison& c = plan_.comparisons[rec.planIndex];
        std::ostringstream l;
        l << rec.planIndex << ',' << (c.genuine ? 'G' : 'I') << ',' << csvEscape(S[c.enroll].id) << ',' << csvEscape(S[c.probe].id) << ','
          << toString(rec.status) << ',' << outcomeCode(rec.outcome) << ',' << rec.ret << ',' << formatDouble(rec.score, 6) << ','
          << formatDouble(rec.rawScore, 9) << ',' << rec.errorCode << ',' << csvEscape(rec.message) << ',' << formatDouble(rec.algoMs, 3)
          << ',' << formatDouble(rec.wallMs, 3) << ',' << rec.flags << ',' << csvEscape(rec.detail) << ',' << rec.worker << ','
          << (rec.reused ? "reused" : "run");
        compareLog.line(l.str());
    };

    // ---- progress reporting
    struct Job { int sample; bool enroll; };
    std::vector<Job> extractJobs;
    for (int s : plan_.enrollSamples) extractJobs.push_back({s, true});
    for (int s : plan_.probeSamples) extractJobs.push_back({s, false});
    Rng orderRng(plan_.seed ^ 0xA5A5A5A5DEADBEEFull);
    orderRng.shuffle(extractJobs);  // interleave Enroll/Attempt calls: call order reveals nothing
    const size_t overallTotal = extractJobs.size() + plan_.comparisons.size();
    Counters cnt;
    std::atomic<size_t> overallDone{0};
    // liveness per worker, written only by the worker's own thread (process handles are not shared across threads)
    std::unique_ptr<std::atomic<bool>[]> alive(new std::atomic<bool>[nW]);
    for (int i = 0; i < nW; ++i) alive[i] = i == 0;
    std::atomic<double> lastReport{0};
    auto report = [&](Progress::Phase ph, size_t total, bool force) {
        if (!onProgress) return;
        const double now = monotonicMs();
        if (!force && now - lastReport.load() < 100) return;  // at most ~10 updates per second
        lastReport = now;
        Progress p;
        p.phase = ph;
        p.done = cnt.done;
        p.total = total;
        p.overallDone = overallDone;
        p.overallTotal = overallTotal;
        p.ok = cnt.ok, p.failed = cnt.failed, p.timeouts = cnt.timeouts, p.crashes = cnt.crashes, p.mismatches = cnt.mismatches;
        p.elapsedSec = (now - t0) / 1000.0;
        p.perSecond = p.elapsedSec > 0 ? p.overallDone / p.elapsedSec : 0;
        p.etaSec = p.overallDone > 0 ? p.elapsedSec * (double(overallTotal) / p.overallDone - 1.0) : -1;
        for (int i = 0; i < nW; ++i) p.workersAlive += alive[i].load() ? 1 : 0;
        std::lock_guard<std::mutex> g(cbMutex);
        onProgress(p);
    };

    // Makes sure a worker's host process is up (after a crash/timeout it was killed). false = cannot recover.
    auto ensureRunning = [&](int wi) {
        AlgoWorker& w = *workers[wi];
        if (w.running()) return true;
        std::string e;
        if (w.start(&e)) {
            if (w.restarts() > 0) event(LogEvent::Level::Warning, "worker " + std::to_string(wi) + " restarted");
            return true;
        }
        event(LogEvent::Level::Error, "worker " + std::to_string(wi) + " cannot start: " + e);
        return false;
    };

    // Runs `body(jobIndex, workerIndex)` for all jobs with nW threads.
    auto parallel = [&](size_t total, const std::function<void(size_t, int)>& body) {
        std::atomic<size_t> next{0};
        std::vector<std::thread> th;
        for (int wi = 0; wi < nW; ++wi)
            th.emplace_back([&, wi] {
                for (;;) {
                    if (cancel_.cancelled()) return;
                    size_t j = next++;
                    if (j >= total) return;
                    body(j, wi);
                    alive[wi] = workers[wi]->running();
                }
            });
        for (auto& t : th) t.join();
    };

    // ---- phase 1: template extraction (Enroll + Attempt interleaved)
    event(LogEvent::Level::Info, "extraction: " + std::to_string(plan_.enrollSamples.size()) + " enroll + " +
                                     std::to_string(plan_.probeSamples.size()) + " attempt templates, " + std::to_string(nW) + " workers");
    report(Progress::Phase::Extracting, extractJobs.size(), true);
    parallel(extractJobs.size(), [&](size_t j, int wi) {
        const Job job = extractJobs[j];
        const fs::path tplName = fs::path(job.enroll ? "enroll" : "attempt") / (safeFileName(S[job.sample].id) + ".tpl");
        if (prev) {  // retry mode: take over results that are not to be re-executed
            const ExtractRecord& pr = (job.enroll ? prev->enrolls : prev->attempts)[job.sample];
            std::vector<uint8_t> tpl;
            const bool reuseOk = pr.done && pr.status == CallStatus::Ok && readFileBytes(prev->templateDir / tplName, tpl) && !tpl.empty();
            const bool keepFail = pr.done && pr.status != CallStatus::Ok && !inRetry(pr.status);
            if (reuseOk || keepFail) {
                ExtractRecord rec = pr;
                rec.reused = rec.done = true;
                if (reuseOk) {
                    if (cfg_.saveTemplates) writeFileBytes(R.templateDir / tplName, tpl.data(), tpl.size());
                    (job.enroll ? enrollTpl : attemptTpl)[job.sample] = std::move(tpl);
                }
                logExtract(rec);
                cnt.count(rec.status);
                (job.enroll ? R.enrolls : R.attempts)[job.sample] = std::move(rec);
                ++overallDone;
                report(Progress::Phase::Extracting, extractJobs.size(), false);
                return;
            }
        }
        ExtractRecord rec;
        rec.sample = job.sample;
        rec.enroll = job.enroll;
        rec.worker = wi;
        GrayImage img;
        std::string e;
        if (!loadImage(S[job.sample].path, img, &e, cfg_.imageWidth, cfg_.imageHeight)) {
            rec.status = CallStatus::ReadError;
            rec.detail = e;
        } else if (img.width != cfg_.imageWidth || img.height != cfg_.imageHeight) {
            rec.status = CallStatus::ReadError;
            rec.detail = "image is " + std::to_string(img.width) + "x" + std::to_string(img.height) + ", sensor expects " +
                         std::to_string(cfg_.imageWidth) + "x" + std::to_string(cfg_.imageHeight);
        } else if (!ensureRunning(wi)) {
            rec.status = CallStatus::HostError;
            rec.detail = "algorithm host could not be started";
        } else {
            ExtractOutcome o = workers[wi]->extract(job.enroll, cfg_.iType, img, cfg_.extractTimeoutMs);
            rec.status = o.status, rec.ret = o.ret, rec.size = o.size, rec.errorCode = o.errorCode;
            rec.message = o.message, rec.detail = o.detail, rec.algoMs = o.algoMs, rec.wallMs = o.wallMs, rec.flags = o.flags;
            if (o.status == CallStatus::Ok) {
                if (cfg_.saveTemplates) writeFileBytes(R.templateDir / tplName, o.tpl.data(), o.tpl.size());
                (job.enroll ? enrollTpl : attemptTpl)[job.sample] = std::move(o.tpl);
            } else if (o.status == CallStatus::Crash || o.status == CallStatus::Timeout) {
                event(LogEvent::Level::Warning, std::string(job.enroll ? "KISA_Enroll" : "KISA_Attempt") + "(" + S[job.sample].id +
                                                    ") " + toString(o.status) + ": " + o.detail);
            }
        }
        if (rec.status == CallStatus::Cancelled) return;  // not a result
        rec.done = true;
        logExtract(rec);
        (job.enroll ? R.enrolls : R.attempts)[job.sample] = std::move(rec);
        cnt.count((job.enroll ? R.enrolls : R.attempts)[job.sample].status);
        ++overallDone;
        report(Progress::Phase::Extracting, extractJobs.size(), false);
    });

    // ---- phase 2: comparisons in plan (randomized) order
    if (!cancel_.cancelled()) {
        cnt.done = 0;
        event(LogEvent::Level::Info, "comparison: " + std::to_string(plan_.comparisons.size()) + " comparisons");
        report(Progress::Phase::Comparing, plan_.comparisons.size(), true);
        parallel(plan_.comparisons.size(), [&](size_t i, int wi) {
            const Comparison& c = plan_.comparisons[i];
            if (prev) {  // retry mode: keep finished comparisons that are not to be re-executed
                const CompareRecord& pr = prev->compares[i];
                if (pr.done && pr.status != CallStatus::Skipped && (pr.status == CallStatus::Ok || !inRetry(pr.status))) {
                    CompareRecord rec = pr;
                    rec.reused = true;
                    rec.planIndex = static_cast<int>(i);
                    logCompare(rec);
                    cnt.count(rec.status);
                    R.compares[i] = std::move(rec);
                    ++overallDone;
                    report(Progress::Phase::Comparing, plan_.comparisons.size(), false);
                    return;
                }
            }
            CompareRecord rec;
            rec.planIndex = static_cast<int>(i);
            rec.worker = wi;
            if (enrollTpl[c.enroll].empty()) {
                rec.status = CallStatus::Skipped;
                rec.outcome = AttemptOutcome::EnrollFailure;
                rec.detail = "no enrollment template (" + std::string(toString(R.enrolls[c.enroll].status)) + ")";
            } else if (attemptTpl[c.probe].empty()) {
                rec.status = CallStatus::Skipped;
                rec.outcome = AttemptOutcome::ProbeFailure;
                rec.detail = "no attempt template (" + std::string(toString(R.attempts[c.probe].status)) + ")";
            } else if (!ensureRunning(wi)) {
                rec.status = CallStatus::HostError;
                rec.outcome = AttemptOutcome::MatchFailure;
                rec.detail = "algorithm host could not be started";
            } else {
                CompareOutcome o = workers[wi]->compare(enrollTpl[c.enroll], attemptTpl[c.probe], cfg_.compareTimeoutMs);
                rec.status = o.status, rec.ret = o.ret, rec.errorCode = o.errorCode, rec.message = o.message;
                rec.detail = o.detail, rec.algoMs = o.algoMs, rec.wallMs = o.wallMs, rec.flags = o.flags;
                rec.rawScore = rec.score = o.score;
                if (o.status == CallStatus::Ok && (o.flags & proto::kScorePrecision)) {
                    switch (cfg_.scorePolicy) {
                        case ScorePolicy::RejectExtraDecimals:
                            rec.status = CallStatus::Mismatch;
                            rec.detail = "score " + formatDouble(o.score, 9) + " has more than 3 decimals (treated as comparison rejection)";
                            break;
                        case ScorePolicy::RoundTo3: rec.score = std::round(o.score * 1000.0) / 1000.0; break;
                        case ScorePolicy::AcceptAsIs: break;
                    }
                }
                rec.outcome = rec.status == CallStatus::Ok ? AttemptOutcome::Ok : AttemptOutcome::MatchFailure;
                if (o.status == CallStatus::Crash || o.status == CallStatus::Timeout)
                    event(LogEvent::Level::Warning, "KISA_Compare(" + S[c.enroll].id + ", " + S[c.probe].id + ") " +
                                                        toString(o.status) + ": " + o.detail);
            }
            if (rec.status == CallStatus::Cancelled) return;
            rec.done = true;
            logCompare(rec);
            cnt.count(rec.status);
            R.compares[i] = std::move(rec);
            ++overallDone;
            report(Progress::Phase::Comparing, plan_.comparisons.size(), false);
        });
    }

    // ---- finish
    for (auto& w : workers) R.workerRestarts += std::max(0, w->restarts());
    for (auto& w : workers) w->shutdown();
    R.cancelled = cancel_.cancelled();
    R.completed = !R.cancelled;
    R.finishedAt = nowIso();
    R.elapsedSec = (monotonicMs() - t0) / 1000.0;
    writeRunIni(R.runDir / "run.ini", R, db_, plan_, R.cancelled ? "cancelled" : "finished");
    event(R.cancelled ? LogEvent::Level::Warning : LogEvent::Level::Info,
          std::string(R.cancelled ? "evaluation cancelled" : "evaluation finished") + " after " + formatDouble(R.elapsedSec, 1) +
              " s (" + std::to_string(R.workerRestarts) + " worker restarts)");
    Progress fin;
    fin.phase = Progress::Phase::Done;
    fin.overallDone = overallDone;
    fin.overallTotal = overallTotal;
    fin.elapsedSec = R.elapsedSec;
    fin.ok = cnt.ok, fin.failed = cnt.failed, fin.timeouts = cnt.timeouts, fin.crashes = cnt.crashes, fin.mismatches = cnt.mismatches;
    fin.perSecond = R.elapsedSec > 0 ? overallDone / R.elapsedSec : 0;
    fin.etaSec = 0;
    if (onProgress) {
        std::lock_guard<std::mutex> g(cbMutex);
        onProgress(fin);
    }
    return R;
}

// ------------------------------------------------------------------------------------------- loading a run
bool loadRun(const fs::path& runDir, Database& db, Plan& plan, RunResult& R, std::string* error, const fs::path& dbOverride) {
    auto fail = [&](const std::string& m) {
        if (error) *error = m;
        return false;
    };
    std::ifstream ini(runDir / "run.ini", std::ios::binary);
    if (!ini) return fail("not an evaluation folder (run.ini missing): " + toUtf8(runDir));
    std::map<std::string, std::string> kv;
    for (std::string line; std::getline(ini, line);) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if (eq != std::string::npos) kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    R = RunResult{};
    RunConfig& c = R.config;
    c.dll = toPath(kv["dll"]);
    c.iType = std::atoi(kv["itype"].c_str());
    if (const SensorProfile* sp = findSensor(c.iType)) c.imageWidth = sp->width, c.imageHeight = sp->height;
    c.workers = std::max(1, std::atoi(kv["workers"].c_str()));
    c.extractTimeoutMs = std::atoi(kv["extract_timeout_ms"].c_str());
    c.compareTimeoutMs = std::atoi(kv["compare_timeout_ms"].c_str());
    c.scorePolicy = kv["score_policy"] == "round"    ? ScorePolicy::RoundTo3
                    : kv["score_policy"] == "accept" ? ScorePolicy::AcceptAsIs
                                                     : ScorePolicy::RejectExtraDecimals;
    c.metricOptions.eerMethod =
        kv["eer_method"] == "interpolated" ? MetricOptions::EerMethod::Interpolated : MetricOptions::EerMethod::FvcEstimate;
    c.metricOptions.probeFailure =
        kv["probe_failure"] == "MF" ? MetricOptions::ProbeFailure::AsMatchFailure : MetricOptions::ProbeFailure::AsEnrollFailure;
    c.outputDir = runDir.parent_path();
    c.saveTemplates = kv["save_templates"] != "0";
    R.runDir = runDir;
    R.templateDir = toPath(kv["template_dir"]);
    R.dllSha256 = kv["dll_sha256"];
    R.dllBits = std::atoi(kv["dll_bits"].c_str());
    R.hostInfo = kv["host_info"];
    R.parentRun = kv["parent_run"];
    R.startedAt = kv["started_at"];
    R.finishedAt = kv["finished_at"];
    R.elapsedSec = std::atof(kv["elapsed_sec"].c_str());
    R.cancelled = kv["state"] != "finished";
    R.completed = !R.cancelled;
    R.workerRestarts = std::atoi(kv["worker_restarts"].c_str());

    const fs::path dbRoot = dbOverride.empty() ? toPath(kv["database"]) : dbOverride;
    std::string err;
    if (!db.scan(dbRoot, static_cast<NamingScheme>(std::atoi(kv["naming"].c_str())), &err))
        return fail("database of this run: " + err + " (select the database folder if it moved)");
    if (!loadPlan(db, runDir / "plan.csv", plan, &err)) return fail("plan.csv: " + err);
    if (!kv["plan_rules"].empty()) plan.rulesText = kv["plan_rules"];
    plan.source = "loaded run " + toUtf8(runDir.filename());

    const size_t nS = db.samples().size();
    R.enrolls.assign(nS, {});
    R.attempts.assign(nS, {});
    R.compares.assign(plan.comparisons.size(), {});

    using Row = std::map<std::string, std::string>;
    auto readCsv = [&](const fs::path& f, const std::function<void(const Row&)>& row) {
        std::ifstream in(f, std::ios::binary);
        if (!in) return false;
        std::vector<std::string> head;
        for (std::string line; std::getline(in, line);) {
            if (head.empty()) {
                if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) line.erase(0, 3);
                head = csvSplit(line);
                continue;
            }
            if (trim(line).empty()) continue;
            auto v = csvSplit(line);
            Row m;
            for (size_t i = 0; i < head.size() && i < v.size(); ++i) m[head[i]] = v[i];
            row(m);
        }
        return true;
    };
    auto num = [](const Row& m, const char* k) {
        auto it = m.find(k);
        return it == m.end() ? 0.0 : std::atof(it->second.c_str());
    };
    auto str = [](const Row& m, const char* k) {
        auto it = m.find(k);
        return it == m.end() ? std::string() : it->second;
    };
    if (!readCsv(runDir / "logs" / "extract.csv", [&](const Row& m) {
            const int s = db.findSample(str(m, "sample"));
            if (s < 0) return;
            ExtractRecord r;
            r.sample = s;
            r.enroll = str(m, "function") == "KISA_Enroll";
            r.status = callStatusFromString(str(m, "status"));
            r.ret = static_cast<int>(num(m, "return"));
            r.size = static_cast<int>(num(m, "size"));
            r.errorCode = static_cast<int>(num(m, "error_code"));
            r.message = str(m, "error_message");
            r.detail = str(m, "detail");
            r.algoMs = num(m, "algo_ms");
            r.wallMs = num(m, "wall_ms");
            r.flags = static_cast<uint32_t>(num(m, "flags"));
            r.worker = static_cast<int>(num(m, "worker"));
            r.reused = str(m, "source") == "reused";
            r.done = true;
            (r.enroll ? R.enrolls : R.attempts)[s] = std::move(r);
        }))
        return fail("logs/extract.csv missing");
    if (!readCsv(runDir / "logs" / "compare.csv", [&](const Row& m) {
            const size_t i = static_cast<size_t>(num(m, "order"));
            if (i >= R.compares.size()) return;
            CompareRecord r;
            r.planIndex = static_cast<int>(i);
            r.status = callStatusFromString(str(m, "status"));
            const std::string oc = str(m, "outcome"), detail = str(m, "detail");
            if (!oc.empty()) r.outcome = outcomeFromCode(oc);
            else if (r.status == CallStatus::Ok) r.outcome = AttemptOutcome::Ok;
            else if (detail.rfind("no enrollment", 0) == 0) r.outcome = AttemptOutcome::EnrollFailure;
            else if (detail.rfind("no attempt", 0) == 0) r.outcome = AttemptOutcome::ProbeFailure;
            else r.outcome = AttemptOutcome::MatchFailure;
            r.ret = static_cast<int>(num(m, "return"));
            r.score = num(m, "score");
            r.rawScore = num(m, "raw_score");
            r.errorCode = static_cast<int>(num(m, "error_code"));
            r.message = str(m, "error_message");
            r.detail = detail;
            r.algoMs = num(m, "algo_ms");
            r.wallMs = num(m, "wall_ms");
            r.flags = static_cast<uint32_t>(num(m, "flags"));
            r.worker = static_cast<int>(num(m, "worker"));
            r.reused = str(m, "source") == "reused";
            r.done = true;
            R.compares[i] = std::move(r);
        }))
        return fail("logs/compare.csv missing");
    return true;
}

}  // namespace fpe

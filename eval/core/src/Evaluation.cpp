#include "eval/Evaluation.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <thread>

#include "eval/AlgoWorker.h"
#include "eval/DllFile.h"
#include "eval/Errors.h"
#include "eval/PlanFile.h"
#include "eval/Protocol.h"
#include "eval/RunFolder.h"
#include "eval/RunLogger.h"
#include "eval/Sha256.h"

namespace fpe {

namespace {
// 템플릿 파일 이름에 쓸 수 없는 글자를 바꾼다
std::string safeFileName(const std::string& id) {
    std::string name = id;
    for (char& c : name)
        if (std::string("/\\:*?\"<>|").find(c) != std::string::npos) c = '_';
    return name;
}

// 단계별 호출 결과 집계. 여러 스레드가 동시에 더하므로 atomic을 쓴다.
struct CallCounters {
    std::atomic<size_t> done{0}, ok{0}, failed{0}, failReturns{0}, timeouts{0}, crashes{0}, mismatches{0};

    void count(CallStatus s) {
        ++done;
        switch (s) {
            case CallStatus::Ok: ++ok; break;
            case CallStatus::Fail: ++failReturns, ++failed; break;
            case CallStatus::Timeout: ++timeouts, ++failed; break;
            case CallStatus::Crash: ++crashes, ++failed; break;
            case CallStatus::Mismatch: ++mismatches, ++failed; break;
            case CallStatus::Cancelled: break;
            default: ++failed; break;
        }
    }
};

// 템플릿 추출 작업 하나
struct ExtractJob {
    int sample;
    bool enroll;
};
}  // namespace

// ================================================================== EvaluationSession
// 평가 한 번을 실행하는 동안의 모든 상태를 담고, 단계별 멤버 함수로 일을 나눈다.
class EvaluationSession {
public:
    EvaluationSession(Evaluation& owner, Evaluation::ProgressCallback onProgress, Evaluation::LogCallback onLog);
    RunResult execute();

private:
    // 준비
    void prepareFolders();
    void startWorkers();
    void prepareRetry();
    // 1단계: 템플릿 추출
    void extractTemplates();
    void extractOne(const ExtractJob& job, int worker);
    bool reuseExtraction(const ExtractJob& job);
    void storeExtraction(const ExtractJob& job, ExtractRecord& record);
    // 2단계: 비교
    void compareAll();
    void compareOne(size_t index, int worker);
    bool reuseComparison(size_t index);
    void applyScorePolicy(CompareRecord& record) const;
    void storeComparison(size_t index, CompareRecord& record);
    // 마무리
    void finish();

    // 도구 함수
    bool ensureRunning(int worker);
    void runParallel(size_t jobCount, const std::function<void(size_t, int)>& work);
    void reportProgress(Progress::Phase phase, size_t total, bool force);
    Progress progressNow(Progress::Phase phase, size_t total) const;
    void log(LogEvent::Level level, const std::string& text);
    [[noreturn]] void fail(const std::string& why);
    bool shouldRetry(CallStatus status) const;
    fs::path templatePath(const fs::path& root, const ExtractJob& job) const;
    void saveTemplate(const ExtractJob& job, const std::vector<uint8_t>& tpl);

    // 입력 (Evaluation 객체가 가진 것을 참조)
    const Database& m_db;
    const Plan& m_plan;
    const RunConfig& m_config;
    CancelToken& m_cancel;
    const std::vector<CallStatus>& m_retryStatuses;
    const RunResult* m_previous;  // 재수행 모드가 아니면 nullptr
    Evaluation::ProgressCallback m_onProgress;
    Evaluation::LogCallback m_onLog;
    std::mutex m_callbackMutex;  // 콜백은 한 번에 하나씩

    // 실행 상태
    RunResult m_result;
    std::unique_ptr<RunLogger> m_logger;
    std::vector<std::unique_ptr<AlgoWorker>> m_workers;
    std::unique_ptr<std::atomic<bool>[]> m_alive;  // 워커별 프로세스 생존 여부 (진행 표시용)
    std::vector<std::vector<uint8_t>> m_enrollTemplates, m_attemptTemplates;  // 영상 번호별 템플릿
    std::vector<ExtractJob> m_extractJobs;
    CallCounters m_counters;
    std::atomic<size_t> m_overallDone{0};
    size_t m_overallTotal = 0;
    std::atomic<double> m_lastReportMs{0};
    double m_startMs = 0;
};

EvaluationSession::EvaluationSession(Evaluation& owner, Evaluation::ProgressCallback onProgress, Evaluation::LogCallback onLog)
    : m_db(owner.m_db),
      m_plan(owner.m_plan),
      m_config(owner.m_config),
      m_cancel(owner.m_cancel),
      m_retryStatuses(owner.m_retryStatuses),
      m_previous(owner.m_previous.get()),
      m_onProgress(std::move(onProgress)),
      m_onLog(std::move(onLog)) {}

RunResult EvaluationSession::execute() {
    m_result.config = m_config;
    m_result.startedAt = nowIso();
    m_cancel.reset();
    m_startMs = monotonicMs();

    prepareFolders();
    startWorkers();
    prepareRetry();
    extractTemplates();
    if (!m_cancel.cancelled()) compareAll();
    finish();
    return m_result;
}

// ------------------------------------------------------------------ 준비
void EvaluationSession::prepareFolders() {
    std::error_code ec;
    m_result.runDir = RunFolder::uniquePath(m_config.outputDir);
    const std::string runName = toUtf8(m_result.runDir.filename());
    m_result.templateDir = m_config.templateDir.empty() ? m_result.runDir / "templates" : m_config.templateDir / runName;
    fs::create_directories(m_result.runDir / "logs", ec);
    if (m_config.saveTemplates) {
        fs::create_directories(m_result.templateDir / "enroll", ec);
        fs::create_directories(m_result.templateDir / "attempt", ec);
    }
    m_logger = std::make_unique<RunLogger>(m_result.runDir / "logs", m_db, m_plan);  // 실패하면 FileError
    try {
        PlanFile::save(m_plan, m_db, m_result.runDir / "plan.csv");
    } catch (const FileError& e) {
        log(LogEvent::Level::Warning, e.what());
    }
}

void EvaluationSession::startWorkers() {
    fs::path hostExe;
    try {
        const DllFile dll(m_config.dll);
        m_result.dllBits = dll.pointerBits();
        m_result.dllSha256 = Sha256::ofFile(m_config.dll);
        hostExe = AlgoWorker::findHostExecutable(m_result.dllBits);
    } catch (const AlgorithmError& e) {
        fail(e.what());
    }
    log(LogEvent::Level::Info, "algorithm " + toUtf8(m_config.dll) + " (" + std::to_string(m_result.dllBits) + "-bit, sha256 " +
                                   m_result.dllSha256 + ")");
    log(LogEvent::Level::Info, "database " + toUtf8(m_db.root()) + ": " + m_db.summary());
    log(LogEvent::Level::Info, "plan " + m_plan.rulesText + " -> " + std::to_string(m_plan.genuineCount()) + " genuine, " +
                                   std::to_string(m_plan.impostorCount()) + " impostor comparisons");

    const int count = std::max(1, m_config.workers);
    for (int i = 0; i < count; ++i) m_workers.push_back(std::make_unique<AlgoWorker>(hostExe, m_config.dll, i, &m_cancel));
    try {
        m_workers[0]->start();  // 첫 워커로 DLL이 로드되는지 먼저 확인한다 (나머지는 필요할 때 시작)
    } catch (const AlgorithmError& e) {
        fail(e.what());
    }
    m_result.hostInfo = m_workers[0]->hostInfo();
    log(LogEvent::Level::Info, "worker 0 ready: " + m_result.hostInfo);
    RunFolder::writeInfo(m_result, m_db, m_plan, "running");

    m_alive.reset(new std::atomic<bool>[count]);
    for (int i = 0; i < count; ++i) m_alive[i] = (i == 0);

    const size_t sampleCount = m_db.samples().size();
    m_result.enrolls.assign(sampleCount, {});
    m_result.attempts.assign(sampleCount, {});
    m_result.compares.assign(m_plan.comparisons.size(), {});
    m_enrollTemplates.assign(sampleCount, {});
    m_attemptTemplates.assign(sampleCount, {});
}

void EvaluationSession::prepareRetry() {
    if (!m_previous) return;
    if (m_previous->enrolls.size() != m_db.samples().size() || m_previous->compares.size() != m_plan.comparisons.size()) {
        m_previous = nullptr;  // 다른 DB/계획의 결과는 재수행에 쓸 수 없다
        return;
    }
    // DLL 파일이 바뀌었거나(다시 빌드, 다른 DLL 지정) iType이 다르면 이전 성공 결과를 섞으면 안 된다.
    // 한 리포트에 두 알고리즘의 점수가 섞이지 않도록 모든 호출을 새로 실행한다.
    std::string changed;
    if (!m_previous->dllSha256.empty() && m_previous->dllSha256 != m_result.dllSha256) changed = "algorithm DLL (SHA-256)";
    else if (m_previous->config.iType != m_config.iType) changed = "iType";
    if (!changed.empty()) {
        log(LogEvent::Level::Warning, "retry of " + toUtf8(m_previous->runDir) + ": " + changed +
                                          " differs from the original run, so nothing is reused and every call is executed again");
        m_previous = nullptr;
        return;
    }
    m_result.parentRun = toUtf8(m_previous->runDir);
    std::string statuses;
    for (CallStatus s : m_retryStatuses) statuses += (statuses.empty() ? "" : ", ") + std::string(toString(s));
    log(LogEvent::Level::Info, "retry of " + m_result.parentRun + " (re-executing: " +
                                   (statuses.empty() ? "unfinished calls only" : statuses) + ")");
}

// ------------------------------------------------------------------ 1단계: 템플릿 추출
void EvaluationSession::extractTemplates() {
    for (int s : m_plan.enrollSamples) m_extractJobs.push_back({s, true});
    for (int s : m_plan.probeSamples) m_extractJobs.push_back({s, false});
    // 등록/인식 호출을 섞는다: 호출 순서로는 아무것도 알 수 없게
    Rng orderRng(m_plan.seed ^ 0xA5A5A5A5DEADBEEFull);
    orderRng.shuffle(m_extractJobs);
    m_overallTotal = m_extractJobs.size() + m_plan.comparisons.size();

    log(LogEvent::Level::Info, "extraction: " + std::to_string(m_plan.enrollSamples.size()) + " enroll + " +
                                   std::to_string(m_plan.probeSamples.size()) + " attempt templates, " +
                                   std::to_string(m_workers.size()) + " workers");
    reportProgress(Progress::Phase::Extracting, m_extractJobs.size(), true);
    runParallel(m_extractJobs.size(), [this](size_t j, int worker) {
        if (!reuseExtraction(m_extractJobs[j])) extractOne(m_extractJobs[j], worker);
    });
}

bool EvaluationSession::reuseExtraction(const ExtractJob& job) {
    if (!m_previous) return false;
    const ExtractRecord& before = (job.enroll ? m_previous->enrolls : m_previous->attempts)[job.sample];
    if (!before.done) return false;
    std::vector<uint8_t> tpl;
    if (before.ok()) {  // 성공한 템플릿은 이전 폴더에서 읽어 그대로 쓴다
        try {
            tpl = readFile(templatePath(m_previous->templateDir, job));
        } catch (const FileError&) {
            return false;  // 템플릿 파일이 없으면 다시 실행
        }
        if (tpl.empty()) return false;
    } else if (shouldRetry(before.status)) {
        return false;  // 다시 실행할 실패
    }
    ExtractRecord record = before;
    record.reused = true;
    if (!tpl.empty()) {
        saveTemplate(job, tpl);
        (job.enroll ? m_enrollTemplates : m_attemptTemplates)[job.sample] = std::move(tpl);
    }
    storeExtraction(job, record);
    return true;
}

void EvaluationSession::extractOne(const ExtractJob& job, int worker) {
    ExtractRecord record;
    record.sample = job.sample;
    record.enroll = job.enroll;
    record.worker = worker;
    GrayImage image;
    bool imageOk = false;
    try {
        image = loadImage(m_db.sample(job.sample).path, m_config.imageWidth, m_config.imageHeight);
        imageOk = true;
    } catch (const ImageError& e) {
        record.status = CallStatus::ReadError;
        record.detail = e.what();
    }

    if (!imageOk) {
        // 영상을 읽지 못함 (위에서 기록)
    } else if (image.width != m_config.imageWidth || image.height != m_config.imageHeight) {
        record.status = CallStatus::ReadError;
        record.detail = "image is " + std::to_string(image.width) + "x" + std::to_string(image.height) + ", sensor expects " +
                        std::to_string(m_config.imageWidth) + "x" + std::to_string(m_config.imageHeight);
    } else if (!ensureRunning(worker)) {
        record.status = CallStatus::HostError;
        record.detail = "algorithm host could not be started";
    } else {
        std::vector<uint8_t> tpl = m_workers[worker]->extract(job.enroll, m_config.iType, image, m_config.extractTimeoutMs, record);
        if (record.ok()) {
            saveTemplate(job, tpl);
            (job.enroll ? m_enrollTemplates : m_attemptTemplates)[job.sample] = std::move(tpl);
        } else if (record.status == CallStatus::Crash || record.status == CallStatus::Timeout) {
            log(LogEvent::Level::Warning, std::string(record.functionName()) + "(" + m_db.sample(job.sample).id + ") " +
                                              toString(record.status) + ": " + record.detail);
        }
    }
    if (record.status == CallStatus::Cancelled) return;  // 중단된 호출은 결과가 아니다
    storeExtraction(job, record);
}

void EvaluationSession::storeExtraction(const ExtractJob& job, ExtractRecord& record) {
    record.done = true;
    m_logger->extract(record);
    m_counters.count(record.status);
    (job.enroll ? m_result.enrolls : m_result.attempts)[job.sample] = record;
    ++m_overallDone;
    reportProgress(Progress::Phase::Extracting, m_extractJobs.size(), false);
}

// ------------------------------------------------------------------ 2단계: 비교
void EvaluationSession::compareAll() {
    m_counters.done = 0;
    log(LogEvent::Level::Info, "comparison: " + std::to_string(m_plan.comparisons.size()) + " comparisons");
    reportProgress(Progress::Phase::Comparing, m_plan.comparisons.size(), true);
    runParallel(m_plan.comparisons.size(), [this](size_t i, int worker) {
        if (!reuseComparison(i)) compareOne(i, worker);
    });
}

bool EvaluationSession::reuseComparison(size_t index) {
    if (!m_previous) return false;
    const CompareRecord& before = m_previous->compares[index];
    if (!before.done || before.status == CallStatus::Skipped) return false;  // 실행되지 않았던 비교는 다시
    if (!before.ok() && shouldRetry(before.status)) return false;
    CompareRecord record = before;
    record.reused = true;
    record.planIndex = static_cast<int>(index);
    storeComparison(index, record);
    return true;
}

void EvaluationSession::compareOne(size_t index, int worker) {
    const Comparison& c = m_plan.comparisons[index];
    CompareRecord record;
    record.planIndex = static_cast<int>(index);
    record.worker = worker;
    if (m_enrollTemplates[c.enroll].empty()) {
        record.status = CallStatus::Skipped;
        record.outcome = AttemptOutcome::EnrollFailure;
        record.detail = "no enrollment template (" + std::string(toString(m_result.enrolls[c.enroll].status)) + ")";
    } else if (m_attemptTemplates[c.probe].empty()) {
        record.status = CallStatus::Skipped;
        record.outcome = AttemptOutcome::ProbeFailure;
        record.detail = "no attempt template (" + std::string(toString(m_result.attempts[c.probe].status)) + ")";
    } else if (!ensureRunning(worker)) {
        record.status = CallStatus::HostError;
        record.outcome = AttemptOutcome::MatchFailure;
        record.detail = "algorithm host could not be started";
    } else {
        m_workers[worker]->compare(m_enrollTemplates[c.enroll], m_attemptTemplates[c.probe], m_config.compareTimeoutMs, record);
        applyScorePolicy(record);
        record.outcome = record.ok() ? AttemptOutcome::Ok : AttemptOutcome::MatchFailure;
        if (record.status == CallStatus::Crash || record.status == CallStatus::Timeout)
            log(LogEvent::Level::Warning, "KISA_Compare(" + m_db.sample(c.enroll).id + ", " + m_db.sample(c.probe).id + ") " +
                                              toString(record.status) + ": " + record.detail);
    }
    if (record.status == CallStatus::Cancelled) return;
    storeComparison(index, record);
}

void EvaluationSession::applyScorePolicy(CompareRecord& record) const {
    if (!record.ok() || !(record.flags & proto::kScorePrecision)) return;
    switch (m_config.scorePolicy) {
        case ScorePolicy::RejectExtraDecimals:
            record.status = CallStatus::Mismatch;
            record.detail = "score " + formatDouble(record.rawScore, 9) + " has more than 3 decimals (treated as comparison rejection)";
            break;
        case ScorePolicy::RoundTo3: record.score = proto::roundScoreTo3(record.rawScore); break;
        case ScorePolicy::AcceptAsIs: break;
    }
}

void EvaluationSession::storeComparison(size_t index, CompareRecord& record) {
    record.done = true;
    m_logger->compare(record);
    m_counters.count(record.status);
    m_result.compares[index] = record;
    ++m_overallDone;
    reportProgress(Progress::Phase::Comparing, m_plan.comparisons.size(), false);
}

// ------------------------------------------------------------------ 마무리
void EvaluationSession::finish() {
    for (auto& w : m_workers) m_result.workerRestarts += std::max(0, w->restarts());
    for (auto& w : m_workers) w->shutdown();
    m_result.cancelled = m_cancel.cancelled();
    m_result.completed = !m_result.cancelled;
    m_result.finishedAt = nowIso();
    m_result.elapsedSec = (monotonicMs() - m_startMs) / 1000.0;
    try {
        RunFolder::writeInfo(m_result, m_db, m_plan, m_result.cancelled ? "cancelled" : "finished");
    } catch (const FileError& e) {
        log(LogEvent::Level::Warning, e.what());
    }
    log(m_result.cancelled ? LogEvent::Level::Warning : LogEvent::Level::Info,
        std::string(m_result.cancelled ? "evaluation cancelled" : "evaluation finished") + " after " +
            formatDouble(m_result.elapsedSec, 1) + " s (" + std::to_string(m_result.workerRestarts) + " worker restarts)");

    Progress last = progressNow(Progress::Phase::Done, 0);
    last.done = 0;
    last.workersAlive = 0;
    last.etaSec = 0;
    last.elapsedSec = m_result.elapsedSec;
    last.perSecond = m_result.elapsedSec > 0 ? m_overallDone / m_result.elapsedSec : 0;
    if (m_onProgress) {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        m_onProgress(last);
    }
}

// ------------------------------------------------------------------ 도구 함수
// 워커의 프로세스가 살아 있게 한다 (시간 초과·충돌 뒤에는 종료되어 있으므로 다시 띄운다).
bool EvaluationSession::ensureRunning(int worker) {
    AlgoWorker& w = *m_workers[worker];
    if (w.running()) return true;
    try {
        w.start();
        if (w.restarts() > 0) log(LogEvent::Level::Warning, "worker " + std::to_string(worker) + " restarted");
        return true;
    } catch (const AlgorithmError& e) {
        log(LogEvent::Level::Error, "worker " + std::to_string(worker) + " cannot start: " + e.what());
        return false;
    }
}

// 워커 수만큼 스레드를 만들어 작업 0..jobCount-1 을 나누어 실행한다. 각 스레드는 자기 워커만 사용한다.
void EvaluationSession::runParallel(size_t jobCount, const std::function<void(size_t, int)>& work) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> threads;
    for (int w = 0; w < static_cast<int>(m_workers.size()); ++w) {
        threads.emplace_back([&, w] {
            for (;;) {
                if (m_cancel.cancelled()) return;
                const size_t job = next++;
                if (job >= jobCount) return;
                work(job, w);
                m_alive[w] = m_workers[w]->running();
            }
        });
    }
    for (std::thread& t : threads) t.join();
}

Progress EvaluationSession::progressNow(Progress::Phase phase, size_t total) const {
    Progress p;
    p.phase = phase;
    p.done = m_counters.done;
    p.total = total;
    p.overallDone = m_overallDone;
    p.overallTotal = m_overallTotal;
    p.ok = m_counters.ok, p.failed = m_counters.failed, p.failReturns = m_counters.failReturns, p.timeouts = m_counters.timeouts;
    p.crashes = m_counters.crashes, p.mismatches = m_counters.mismatches;
    p.elapsedSec = (monotonicMs() - m_startMs) / 1000.0;
    p.perSecond = p.elapsedSec > 0 ? p.overallDone / p.elapsedSec : 0;
    p.etaSec = p.overallDone > 0 ? p.elapsedSec * (double(m_overallTotal) / p.overallDone - 1.0) : -1;
    for (size_t i = 0; i < m_workers.size(); ++i) p.workersAlive += m_alive[i].load() ? 1 : 0;
    return p;
}

void EvaluationSession::reportProgress(Progress::Phase phase, size_t total, bool force) {
    if (!m_onProgress) return;
    const double now = monotonicMs();
    if (!force && now - m_lastReportMs.load() < 100) return;  // 1초에 최대 10번
    m_lastReportMs = now;
    const Progress p = progressNow(phase, total);
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_onProgress(p);
}

void EvaluationSession::log(LogEvent::Level level, const std::string& text) {
    if (m_logger) m_logger->event(level, text);
    if (m_onLog) {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        m_onLog({level, text});
    }
}

void EvaluationSession::fail(const std::string& why) {
    log(LogEvent::Level::Error, why);
    throw AlgorithmError(why);
}

bool EvaluationSession::shouldRetry(CallStatus status) const {
    return std::find(m_retryStatuses.begin(), m_retryStatuses.end(), status) != m_retryStatuses.end();
}

fs::path EvaluationSession::templatePath(const fs::path& root, const ExtractJob& job) const {
    return root / (job.enroll ? "enroll" : "attempt") / (safeFileName(m_db.sample(job.sample).id) + ".tpl");
}

void EvaluationSession::saveTemplate(const ExtractJob& job, const std::vector<uint8_t>& tpl) {
    if (!m_config.saveTemplates) return;
    try {
        writeFile(templatePath(m_result.templateDir, job), tpl.data(), tpl.size());
    } catch (const FileError& e) {
        log(LogEvent::Level::Warning, e.what());
    }
}

// ================================================================== Evaluation
Evaluation::Evaluation(const Database& db, const Plan& plan, RunConfig config)
    : m_db(db), m_plan(plan), m_config(std::move(config)) {}

void Evaluation::setRetry(std::shared_ptr<const RunResult> previous, std::vector<CallStatus> statuses) {
    m_previous = std::move(previous);
    m_retryStatuses = std::move(statuses);
}

RunResult Evaluation::run(ProgressCallback onProgress, LogCallback onLog) {
    EvaluationSession session(*this, std::move(onProgress), std::move(onLog));
    return session.execute();
}

std::vector<std::string> Evaluation::preflight(const Database& db, const Plan& plan, const RunConfig& config) {
    std::vector<std::string> issues;
    std::error_code ec;
    if (config.dll.empty() || !fs::exists(config.dll, ec)) {
        issues.push_back("algorithm DLL not found: " + toUtf8(config.dll));
    } else {
        try {
            const DllFile dll(config.dll);
            try {
                AlgoWorker::findHostExecutable(dll.pointerBits());
            } catch (const AlgorithmError& e) {
                issues.push_back(e.what());
            }
            for (const std::string& f : dll.missingKisaFunctions()) issues.push_back("DLL does not export " + f);
        } catch (const AlgorithmError& e) {
            issues.push_back("invalid DLL: " + std::string(e.what()));
        }
    }
    if (config.imageWidth <= 0 || config.imageHeight <= 0) issues.push_back("unknown image size for iType " + std::to_string(config.iType));
    if (plan.comparisons.empty()) issues.push_back("the test plan has no comparisons");
    if (config.workers < 1 || config.workers > 64) issues.push_back("number of parallel workers must be 1..64");
    if (config.outputDir.empty()) issues.push_back("no output folder selected");

    // 계획에 쓰이는 영상을 한 번씩 읽어 본다
    std::vector<char> needed(db.samples().size(), 0);
    for (int s : plan.enrollSamples) needed[s] = 1;
    for (int s : plan.probeSamples) needed[s] = 1;
    int problems = 0;
    for (size_t i = 0; i < needed.size(); ++i) {
        if (!needed[i]) continue;
        const Sample& sample = db.samples()[i];
        try {
            const GrayImage image = loadImage(sample.path, config.imageWidth, config.imageHeight);
            if (image.width != config.imageWidth || image.height != config.imageHeight) {
                if (problems++ < 5)
                    issues.push_back(sample.id + " is " + std::to_string(image.width) + "x" + std::to_string(image.height) +
                                     " but iType " + std::to_string(config.iType) + " expects " + std::to_string(config.imageWidth) +
                                     "x" + std::to_string(config.imageHeight));
            }
        } catch (const ImageError& e) {
            if (problems++ < 5) issues.push_back("cannot read " + sample.id + ": " + e.what());
        }
    }
    if (problems > 5) issues.push_back("... " + std::to_string(problems - 5) + " more image problems");
    return issues;
}

}  // namespace fpe

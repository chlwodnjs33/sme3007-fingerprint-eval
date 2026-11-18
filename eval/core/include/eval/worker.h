// One isolated algorithm process (AlgoHost) plus the request/response logic around it.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "eval/image.h"

namespace fpe {

// Outcome of one algorithm call as seen by the evaluator.
enum class CallStatus {
    Ok,          // function returned success and passed all checks
    Fail,        // function returned failure (return value <= 0)
    Mismatch,    // returned "success" but the output/behaviour is inconsistent (see proto::MismatchFlag)
    Timeout,     // no answer within the time limit; the process was killed
    Crash,       // the algorithm faulted or the process died
    ReadError,   // the image could not be read (counted like a failed extraction, as K-NBTC does)
    Skipped,     // not executed because a prerequisite template is missing (enroll/attempt failure)
    Cancelled,   // stopped by the user
    HostError,   // evaluator-side problem (cannot start host, protocol error)
};
const char* toString(CallStatus s);

struct ExtractOutcome {
    CallStatus status = CallStatus::HostError;
    int ret = 0, size = 0, errorCode = 0;
    std::string message;   // algorithm's error message
    std::string detail;    // evaluator's explanation (fault, mismatch reasons)
    double algoMs = 0, wallMs = 0;
    uint32_t flags = 0;    // proto::MismatchFlag
    std::vector<uint8_t> tpl;
};

struct CompareOutcome {
    CallStatus status = CallStatus::HostError;
    int ret = 0, errorCode = 0;
    double score = 0;
    std::string message, detail;
    double algoMs = 0, wallMs = 0;
    uint32_t flags = 0;
};

// Shared cancellation signal (wraps a Win32 manual-reset event).
class CancelToken {
public:
    CancelToken();
    ~CancelToken();
    CancelToken(const CancelToken&) = delete;
    CancelToken& operator=(const CancelToken&) = delete;
    void cancel();
    void reset();
    bool cancelled() const;
    void* handle() const { return h_; }

private:
    void* h_ = nullptr;
};

class AlgoWorker {
public:
    AlgoWorker(fs::path hostExe, fs::path dll, int id, const CancelToken* cancel);
    ~AlgoWorker();
    AlgoWorker(const AlgoWorker&) = delete;
    AlgoWorker& operator=(const AlgoWorker&) = delete;

    // Starts the host process and loads the DLL. Safe to call again after a crash.
    bool start(std::string* error, int loadTimeoutMs = 30000);
    bool running() const;
    void kill();      // immediate TerminateProcess
    void shutdown();  // polite quit, then kill
    const std::string& hostInfo() const { return hostInfo_; }
    int restarts() const { return restarts_; }

    ExtractOutcome extract(bool enroll, int iType, const GrayImage& img, int timeoutMs);
    CompareOutcome compare(const std::vector<uint8_t>& enrollTpl, const std::vector<uint8_t>& attemptTpl, int timeoutMs);

private:
    struct Impl;
    struct Exchange;
    Exchange transact(uint32_t requestType, const std::vector<uint8_t>& payload, int timeoutMs);

    std::unique_ptr<Impl> d_;
    fs::path hostExe_, dll_;
    int id_;
    const CancelToken* cancel_;
    std::string hostInfo_;
    int restarts_ = -1;
};

// Path of AlgoHost32.exe / AlgoHost64.exe for a DLL bitness, searched next to the running executable
// (and in FPEVAL_HOST_DIR if set).
fs::path findHostExecutable(int pointerBits, std::string* error);

}  // namespace fpe

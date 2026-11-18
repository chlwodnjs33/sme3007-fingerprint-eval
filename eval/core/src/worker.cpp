#include "eval/worker.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <mutex>

#include "eval/protocol.h"

namespace fpe {

const char* toString(CallStatus s) {
    switch (s) {
        case CallStatus::Ok: return "OK";
        case CallStatus::Fail: return "FAIL";
        case CallStatus::Mismatch: return "MISMATCH";
        case CallStatus::Timeout: return "TIMEOUT";
        case CallStatus::Crash: return "CRASH";
        case CallStatus::ReadError: return "READ_ERROR";
        case CallStatus::Skipped: return "SKIPPED";
        case CallStatus::Cancelled: return "CANCELLED";
        case CallStatus::HostError: return "HOST_ERROR";
    }
    return "?";
}

// ------------------------------------------------------------------------------------------- CancelToken
CancelToken::CancelToken() { h_ = CreateEventW(nullptr, TRUE, FALSE, nullptr); }
CancelToken::~CancelToken() { if (h_) CloseHandle(static_cast<HANDLE>(h_)); }
void CancelToken::cancel() { SetEvent(static_cast<HANDLE>(h_)); }
void CancelToken::reset() { ResetEvent(static_cast<HANDLE>(h_)); }
bool CancelToken::cancelled() const { return WaitForSingleObject(static_cast<HANDLE>(h_), 0) == WAIT_OBJECT_0; }

// ------------------------------------------------------------------------------------------- job object
namespace {
// All hosts belong to one job that is closed (killing them) when the evaluator process exits for any reason.
HANDLE evaluatorJob() {
    static HANDLE job = [] {
        HANDLE j = CreateJobObjectW(nullptr, nullptr);
        if (j) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
            li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION;
            SetInformationJobObject(j, JobObjectExtendedLimitInformation, &li, sizeof li);
        }
        return j;
    }();
    return job;
}

std::atomic<unsigned> g_pipeCounter{0};

std::string exitCodeText(DWORD code) {
    char b[96];
    switch (code) {
        case 0xC0000005: return "process terminated: access violation (0xC0000005)";
        case 0xC00000FD: return "process terminated: stack overflow (0xC00000FD)";
        case 0xC0000409: return "process terminated: fail-fast / stack buffer overrun (0xC0000409)";
        case 0xC0000374: return "process terminated: heap corruption (0xC0000374)";
        case 3: return "process terminated: abort() or fault report (exit code 3)";
    }
    std::snprintf(b, sizeof b, "process exited unexpectedly (exit code %lu / 0x%08lX)", static_cast<unsigned long>(code),
                  static_cast<unsigned long>(code));
    return b;
}

std::string mismatchText(uint32_t f) {
    std::string s;
    auto add = [&](uint32_t bit, const char* t) {
        if (f & bit) s += (s.empty() ? "" : "; ") + std::string(t);
    };
    add(proto::kWroteBeyondSize, "wrote template bytes beyond the reported size");
    add(proto::kSizeInvalid, "reported template size invalid (<=0 or >=1,000,000)");
    add(proto::kReturnInvalid, "return value is neither 1 (success) nor <=0 (failure)");
    add(proto::kMessageUnterminated, "error message not NUL-terminated within 256 bytes");
    add(proto::kScoreOutOfRange, "score is NaN or outside [0,1]");
    add(proto::kScorePrecision, "score has more than 3 decimal places");
    add(proto::kInputModified, "algorithm modified its input buffer");
    return s;
}
}  // namespace

// ------------------------------------------------------------------------------------------- Impl
struct AlgoWorker::Impl {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    HANDLE process = nullptr;
    HANDLE ioEvent = nullptr;
    DWORD exitCode = 0;

    Impl() { ioEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr); }
    ~Impl() {
        close();
        if (ioEvent) CloseHandle(ioEvent);
    }
    void close() {
        if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe), pipe = INVALID_HANDLE_VALUE;
        if (process) CloseHandle(process), process = nullptr;
    }
    bool alive() const { return process && WaitForSingleObject(process, 0) == WAIT_TIMEOUT; }

    enum class Io { Done, Timeout, ProcessExit, Cancelled, Error };

    // The pipe breaks slightly before the process handle is signalled when the host dies (e.g. the algorithm calls
    // exit()); wait briefly so such a death is reported as a crash rather than a communication error.
    Io brokenPipe() const {
        if (process && WaitForSingleObject(process, 1000) == WAIT_OBJECT_0) return Io::ProcessExit;
        return Io::Error;
    }

    // Transfers exactly n bytes with an absolute deadline, watching the host process and the cancel event.
    Io transfer(bool isRead, void* buf, DWORD n, double deadline, HANDLE cancel) {
        auto* p = static_cast<uint8_t*>(buf);
        while (n > 0) {
            OVERLAPPED ov{};
            ResetEvent(ioEvent);
            ov.hEvent = ioEvent;
            DWORD got = 0;
            BOOL ok = isRead ? ReadFile(pipe, p, n, nullptr, &ov) : WriteFile(pipe, p, n, nullptr, &ov);
            if (!ok && GetLastError() != ERROR_IO_PENDING) return brokenPipe();
            for (;;) {
                double left = deadline - monotonicMs();
                DWORD wait = left <= 0 ? 0 : static_cast<DWORD>(left);
                HANDLE hs[3] = {ioEvent, process, cancel};
                DWORD r = WaitForMultipleObjects(cancel ? 3 : 2, hs, FALSE, wait);
                if (r == WAIT_OBJECT_0) break;
                Io why = r == WAIT_OBJECT_0 + 1 ? Io::ProcessExit : r == WAIT_OBJECT_0 + 2 ? Io::Cancelled : Io::Timeout;
                if (why == Io::ProcessExit && WaitForSingleObject(ioEvent, 200) == WAIT_OBJECT_0) break;  // data raced the exit
                CancelIoEx(pipe, &ov);
                GetOverlappedResult(pipe, &ov, &got, TRUE);
                return why;
            }
            if (!GetOverlappedResult(pipe, &ov, &got, FALSE) || got == 0) return brokenPipe();
            p += got;
            n -= got;
        }
        return Io::Done;
    }
};

AlgoWorker::AlgoWorker(fs::path hostExe, fs::path dll, int id, const CancelToken* cancel)
    : d_(std::make_unique<Impl>()), hostExe_(std::move(hostExe)), dll_(std::move(dll)), id_(id), cancel_(cancel) {}

AlgoWorker::~AlgoWorker() { shutdown(); }

bool AlgoWorker::running() const { return d_->alive(); }

void AlgoWorker::kill() {
    if (d_->process) {
        TerminateProcess(d_->process, 0xDEAD);
        WaitForSingleObject(d_->process, 2000);
    }
    d_->close();
}

void AlgoWorker::shutdown() {
    if (d_->alive() && d_->pipe != INVALID_HANDLE_VALUE) {
        proto::Header h{proto::kRequestMagic, static_cast<uint32_t>(proto::Request::Quit), 0};
        d_->transfer(false, &h, sizeof h, monotonicMs() + 500, nullptr);
        WaitForSingleObject(d_->process, 1000);
    }
    kill();
}

bool AlgoWorker::start(std::string* error, int loadTimeoutMs) {
    kill();
    ++restarts_;
    auto fail = [&](const std::string& m) {
        if (error) *error = m;
        kill();
        return false;
    };
    wchar_t name[128];
    swprintf(name, 128, L"\\\\.\\pipe\\fpeval-%lu-%d-%u", GetCurrentProcessId(), id_, g_pipeCounter.fetch_add(1));
    d_->pipe = CreateNamedPipeW(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 1 << 20,
                                1 << 20, 0, nullptr);
    if (d_->pipe == INVALID_HANDLE_VALUE) return fail("CreateNamedPipe failed (" + std::to_string(GetLastError()) + ")");

    std::wstring cmd = L"\"" + hostExe_.wstring() + L"\" --pipe " + name;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    std::wstring hostDir = hostExe_.parent_path().wstring();
    if (!CreateProcessW(hostExe_.wstring().c_str(), cmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, hostDir.c_str(), &si, &pi))
        return fail("cannot start " + toUtf8(hostExe_.filename()) + " (Win32 error " + std::to_string(GetLastError()) + ")");
    if (HANDLE job = evaluatorJob()) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    d_->process = pi.hProcess;

    OVERLAPPED ov{};
    ResetEvent(d_->ioEvent);
    ov.hEvent = d_->ioEvent;
    if (!ConnectNamedPipe(d_->pipe, &ov)) {
        DWORD e = GetLastError();
        if (e == ERROR_IO_PENDING) {
            HANDLE hs[2] = {d_->ioEvent, d_->process};
            if (WaitForMultipleObjects(2, hs, FALSE, 10000) != WAIT_OBJECT_0) {
                CancelIoEx(d_->pipe, &ov);
                return fail("algorithm host did not connect");
            }
        } else if (e != ERROR_PIPE_CONNECTED) {
            return fail("ConnectNamedPipe failed (" + std::to_string(e) + ")");
        }
    }

    // Hello: load the DLL inside the host.
    proto::Writer w;
    w.str(toUtf8(fs::absolute(dll_)));
    proto::Header h{proto::kRequestMagic, static_cast<uint32_t>(proto::Request::Hello), static_cast<uint32_t>(w.data().size())};
    const double deadline = monotonicMs() + loadTimeoutMs;
    HANDLE cancel = cancel_ ? static_cast<HANDLE>(cancel_->handle()) : nullptr;
    if (d_->transfer(false, &h, sizeof h, deadline, cancel) != Impl::Io::Done ||
        d_->transfer(false, w.data().data(), static_cast<DWORD>(w.data().size()), deadline, cancel) != Impl::Io::Done)
        return fail("cannot send request to the algorithm host");
    proto::Header rh;
    Impl::Io io = d_->transfer(true, &rh, sizeof rh, deadline, cancel);
    if (io != Impl::Io::Done) {
        if (io == Impl::Io::ProcessExit) {
            GetExitCodeProcess(d_->process, &d_->exitCode);
            return fail("DLL load crashed the host: " + exitCodeText(d_->exitCode));
        }
        return fail(io == Impl::Io::Timeout ? "DLL load timed out (DllMain hangs?)" : "no answer from algorithm host");
    }
    std::vector<uint8_t> payload(rh.length);
    if (rh.magic != proto::kResponseMagic || rh.length > (1u << 20) ||
        (rh.length && d_->transfer(true, payload.data(), rh.length, deadline, cancel) != Impl::Io::Done))
        return fail("protocol error while loading the DLL");
    proto::Reader rd(payload.data(), payload.size());
    if (static_cast<proto::HostStatus>(rh.type) != proto::HostStatus::Ok) {
        std::string why = rd.str();
        return fail("cannot load DLL: " + (why.empty() ? std::string("unknown reason") : why));
    }
    uint32_t bits = rd.u32();
    hostInfo_ = std::to_string(bits) + "-bit host, " + rd.str();
    return true;
}

// Sends one request and reads the whole response. Transport-level failures (timeout, crash, cancel) are
// turned into a CallStatus and the host process is killed so the next call starts a fresh one.
struct AlgoWorker::Exchange {
    bool ok = false;
    CallStatus status = CallStatus::HostError;
    proto::HostStatus hostStatus = proto::HostStatus::Ok;
    std::vector<uint8_t> payload;
    std::string detail;
    double wallMs = 0;
};

AlgoWorker::Exchange AlgoWorker::transact(uint32_t type, const std::vector<uint8_t>& req, int timeoutMs) {
    Exchange ex;
    const double t0 = monotonicMs();
    if (!d_->alive()) {
        ex.detail = "algorithm host is not running";
        return ex;
    }
    HANDLE cancel = cancel_ ? static_cast<HANDLE>(cancel_->handle()) : nullptr;
    const double deadline = t0 + timeoutMs;
    proto::Header h{proto::kRequestMagic, type, static_cast<uint32_t>(req.size())};
    Impl::Io io = d_->transfer(false, &h, sizeof h, deadline, cancel);
    if (io == Impl::Io::Done)  // WriteFile does not modify the buffer
        io = d_->transfer(false, const_cast<uint8_t*>(req.data()), static_cast<DWORD>(req.size()), deadline, cancel);
    proto::Header rh{};
    if (io == Impl::Io::Done) io = d_->transfer(true, &rh, sizeof rh, deadline, cancel);
    if (io == Impl::Io::Done) {
        if (rh.magic != proto::kResponseMagic || rh.length > 64u * 1024 * 1024) {
            io = Impl::Io::Error;
        } else {
            ex.payload.resize(rh.length);
            // the result is computed once the header arrives; allow a grace period for the payload transfer
            if (rh.length) io = d_->transfer(true, ex.payload.data(), rh.length, monotonicMs() + 5000, cancel);
        }
    }
    ex.wallMs = monotonicMs() - t0;
    switch (io) {
        case Impl::Io::Done:
            ex.ok = true;
            ex.hostStatus = static_cast<proto::HostStatus>(rh.type);
            return ex;
        case Impl::Io::Timeout:
            ex.status = CallStatus::Timeout;
            ex.detail = "no result within " + std::to_string(timeoutMs) + " ms; process killed";
            break;
        case Impl::Io::Cancelled:
            ex.status = CallStatus::Cancelled;
            ex.detail = "cancelled by user";
            break;
        case Impl::Io::ProcessExit:
            GetExitCodeProcess(d_->process, &d_->exitCode);
            ex.status = CallStatus::Crash;
            ex.detail = exitCodeText(d_->exitCode);
            break;
        default:
            ex.status = CallStatus::HostError;
            ex.detail = "communication with the algorithm host failed";
            break;
    }
    kill();
    return ex;
}

namespace {
template <typename F>
void describeFault(proto::Reader& rd, F&& set) {
    auto fault = static_cast<proto::Fault>(rd.u32());
    rd.u32();
    std::string detail = rd.str();
    const char* kind = "";
    switch (fault) {
        case proto::Fault::GuardOverrunOutput: kind = "wrote past the end of an output buffer: "; break;
        case proto::Fault::GuardOverrunInput: kind = "read past the end of an input buffer: "; break;
        default: break;
    }
    set(std::string(kind) + detail);
}
}  // namespace

ExtractOutcome AlgoWorker::extract(bool enroll, int iType, const GrayImage& img, int timeoutMs) {
    proto::Writer w;
    w.u8(enroll ? 0 : 1);
    w.i32(iType);
    w.u32(static_cast<uint32_t>(img.width));
    w.u32(static_cast<uint32_t>(img.height));
    w.bytes(img.pixels.data(), img.pixels.size());
    Exchange ex = transact(static_cast<uint32_t>(proto::Request::Extract), w.data(), timeoutMs);

    ExtractOutcome o;
    o.wallMs = ex.wallMs;
    if (!ex.ok) {
        o.status = ex.status;
        o.detail = ex.detail;
        return o;
    }
    proto::Reader rd(ex.payload.data(), ex.payload.size());
    if (ex.hostStatus == proto::HostStatus::Exception) {
        o.status = CallStatus::Crash;
        describeFault(rd, [&](std::string s) { o.detail = std::move(s); });
        kill();  // host exits by itself; make sure
        return o;
    }
    if (ex.hostStatus != proto::HostStatus::Ok) {
        o.status = CallStatus::HostError;
        o.detail = "host rejected the request";
        return o;
    }
    o.ret = rd.i32();
    o.size = rd.i32();
    o.errorCode = rd.i32();
    o.message = rd.str();
    o.algoMs = rd.f64();
    o.flags = rd.u32();
    uint32_t n = 0;
    const uint8_t* t = rd.bytes(&n);
    if (!rd.ok()) {
        o.status = CallStatus::HostError;
        o.detail = "malformed response";
        return o;
    }
    if (t && n) o.tpl.assign(t, t + n);
    const uint32_t serious = proto::kWroteBeyondSize | proto::kSizeInvalid | proto::kReturnInvalid | proto::kInputModified;
    o.detail = mismatchText(o.flags);
    if (o.ret == 1 && !(o.flags & serious)) o.status = CallStatus::Ok;
    else if (o.flags & serious) o.status = CallStatus::Mismatch;
    else o.status = CallStatus::Fail;
    return o;
}

CompareOutcome AlgoWorker::compare(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, int timeoutMs) {
    proto::Writer w;
    w.bytes(a.data(), a.size());
    w.bytes(b.data(), b.size());
    Exchange ex = transact(static_cast<uint32_t>(proto::Request::Compare), w.data(), timeoutMs);

    CompareOutcome o;
    o.wallMs = ex.wallMs;
    if (!ex.ok) {
        o.status = ex.status;
        o.detail = ex.detail;
        return o;
    }
    proto::Reader rd(ex.payload.data(), ex.payload.size());
    if (ex.hostStatus == proto::HostStatus::Exception) {
        o.status = CallStatus::Crash;
        describeFault(rd, [&](std::string s) { o.detail = std::move(s); });
        kill();
        return o;
    }
    if (ex.hostStatus != proto::HostStatus::Ok) {
        o.status = CallStatus::HostError;
        o.detail = "host rejected the request";
        return o;
    }
    o.ret = rd.i32();
    o.score = rd.f64();
    o.errorCode = rd.i32();
    o.message = rd.str();
    o.algoMs = rd.f64();
    o.flags = rd.u32();
    if (!rd.ok()) {
        o.status = CallStatus::HostError;
        o.detail = "malformed response";
        return o;
    }
    o.detail = mismatchText(o.flags);
    const uint32_t serious = proto::kReturnInvalid | proto::kScoreOutOfRange | proto::kInputModified;
    if (o.ret == 1 && !(o.flags & serious)) o.status = CallStatus::Ok;  // precision is judged by the score policy
    else if (o.flags & serious) o.status = CallStatus::Mismatch;
    else o.status = CallStatus::Fail;
    return o;
}

fs::path findHostExecutable(int pointerBits, std::string* error) {
    const wchar_t* name = pointerBits == 32 ? L"AlgoHost32.exe" : L"AlgoHost64.exe";
    std::vector<fs::path> dirs;
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    if (n) dirs.push_back(fs::path(std::wstring(buf, n)).parent_path());
    if (DWORD m = GetEnvironmentVariableW(L"FPEVAL_HOST_DIR", buf, static_cast<DWORD>(std::size(buf)))) dirs.emplace_back(std::wstring(buf, m));
    for (const auto& d : dirs) {
        std::error_code ec;
        if (fs::exists(d / name, ec)) return d / name;
    }
    if (error) *error = toUtf8(fs::path(name)) + " not found next to the evaluator (needed for " +
                        std::to_string(pointerBits) + "-bit DLLs)";
    return {};
}

}  // namespace fpe

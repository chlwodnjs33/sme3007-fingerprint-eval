#include "eval/AlgoWorker.h"

#include <windows.h>

#include <cstdio>

#include "eval/Errors.h"

namespace fpe {

std::atomic<unsigned> AlgoWorker::s_pipeCounter{0};  // static 멤버 변수의 정의

namespace {
// 모든 호스트 프로세스를 하나의 Job에 넣는다. 평가 프로그램이 어떤 이유로든 끝나면 Job이 닫히면서
// 호스트들도 함께 종료된다.
HANDLE evaluatorJob() {
    static HANDLE job = [] {  // [static 지역 변수] 처음 한 번만 만든다
        HANDLE j = CreateJobObjectW(nullptr, nullptr);
        if (j) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
            limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION;
            SetInformationJobObject(j, JobObjectExtendedLimitInformation, &limits, sizeof limits);
        }
        return j;
    }();
    return job;
}

// 호스트 프로세스를 처음부터 Job 안에서 만든다 (Windows 10 이상: PROC_THREAD_ATTRIBUTE_JOB_LIST).
// 만든 뒤에 AssignProcessToJobObject 로 넣으면, 그 사이에 평가 프로그램이 강제 종료될 때
// 일시 정지된 호스트가 Job 밖에 남아 영원히 끝나지 않는다. 속성을 쓸 수 없을 때만 예전 방식으로 넣는다.
bool createHostProcess(const std::wstring& exe, std::wstring& command, const std::wstring& directory, PROCESS_INFORMATION& info) {
    HANDLE job = evaluatorJob();
    SIZE_T bytes = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
    std::vector<uint8_t> buffer(bytes);
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
    const bool initialized = job && bytes && InitializeProcThreadAttributeList(attributes, 1, 0, &bytes);
    const bool inJob = initialized && UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &job, sizeof job, nullptr, nullptr);

    auto create = [&](bool withJob) {
        STARTUPINFOEXW startup{};
        startup.StartupInfo.cb = sizeof startup;
        startup.lpAttributeList = withJob ? attributes : nullptr;
        const DWORD flags = CREATE_NO_WINDOW | CREATE_SUSPENDED | (withJob ? EXTENDED_STARTUPINFO_PRESENT : 0);
        return CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, flags, nullptr, directory.c_str(),
                              &startup.StartupInfo, &info) != FALSE;
    };
    const bool createdInJob = inJob && create(true);
    const bool created = createdInJob || create(false);
    const DWORD error = GetLastError();
    if (initialized) DeleteProcThreadAttributeList(attributes);
    if (!created) {
        SetLastError(error);
        return false;
    }
    if (!createdInJob && job) AssignProcessToJobObject(job, info.hProcess);
    return true;
}

std::string exitCodeText(DWORD code) {
    switch (code) {
        case 0xC0000005: return "process terminated: access violation (0xC0000005)";
        case 0xC00000FD: return "process terminated: stack overflow (0xC00000FD)";
        case 0xC0000409: return "process terminated: fail-fast / stack buffer overrun (0xC0000409)";
        case 0xC0000374: return "process terminated: heap corruption (0xC0000374)";
        case 3: return "process terminated: abort() or fault report (exit code 3)";
    }
    char text[96];
    std::snprintf(text, sizeof text, "process exited unexpectedly (exit code %lu / 0x%08lX)", static_cast<unsigned long>(code),
                  static_cast<unsigned long>(code));
    return text;
}

std::string mismatchText(uint32_t flags) {
    std::string text;
    auto add = [&](uint32_t bit, const char* reason) {
        if (flags & bit) text += (text.empty() ? "" : "; ") + std::string(reason);
    };
    add(proto::kWroteBeyondSize, "wrote template bytes beyond the reported size");
    add(proto::kSizeInvalid, "reported template size invalid (<=0 or >=1,000,000)");
    add(proto::kReturnInvalid, "return value is neither 1 (success) nor <=0 (failure)");
    add(proto::kMessageUnterminated, "error message not NUL-terminated within 256 bytes");
    add(proto::kScoreOutOfRange, "score is NaN or outside [0,1]");
    add(proto::kScorePrecision, "score has more than 3 decimal places");
    add(proto::kInputModified, "algorithm modified its input buffer");
    return text;
}
}  // namespace

// ================================================================== HostConnection
// 호스트 프로세스 핸들과 파이프. 시간 제한·프로세스 종료·중단 신호를 함께 감시하며 데이터를 주고받는다.
class HostConnection {
public:
    enum class Io { Done, Timeout, ProcessExit, Cancelled, Error };

    HostConnection() : m_ioEvent(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
    ~HostConnection() {
        close();
        if (m_ioEvent) CloseHandle(m_ioEvent);
    }
    HostConnection(const HostConnection&) = delete;
    HostConnection& operator=(const HostConnection&) = delete;

    HANDLE pipe = INVALID_HANDLE_VALUE;
    HANDLE process = nullptr;

    void close() {
        if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe), pipe = INVALID_HANDLE_VALUE;
        if (process) CloseHandle(process), process = nullptr;
    }
    bool alive() const { return process && WaitForSingleObject(process, 0) == WAIT_TIMEOUT; }
    DWORD exitCode() const {
        DWORD code = 0;
        GetExitCodeProcess(process, &code);
        return code;
    }
    HANDLE ioEvent() const { return m_ioEvent; }

    // 호스트가 죽으면 프로세스 핸들보다 파이프가 조금 먼저 끊긴다 (예: 알고리즘이 exit() 호출).
    // 잠시 기다려 이런 경우를 통신 오류가 아니라 충돌로 보고한다.
    Io brokenPipe() const {
        if (process && WaitForSingleObject(process, 1000) == WAIT_OBJECT_0) return Io::ProcessExit;
        return Io::Error;
    }

    // 정확히 n바이트를 주고받는다. deadline(절대 시각, ms)까지 끝나지 않으면 Timeout.
    Io transfer(bool isRead, void* buffer, DWORD n, double deadline, HANDLE cancel) {
        auto* p = static_cast<uint8_t*>(buffer);
        while (n > 0) {
            OVERLAPPED ov{};
            ResetEvent(m_ioEvent);
            ov.hEvent = m_ioEvent;
            DWORD moved = 0;
            const BOOL ok = isRead ? ReadFile(pipe, p, n, nullptr, &ov) : WriteFile(pipe, p, n, nullptr, &ov);
            if (!ok && GetLastError() != ERROR_IO_PENDING) return brokenPipe();
            for (;;) {
                const double left = deadline - monotonicMs();
                const DWORD wait = left <= 0 ? 0 : static_cast<DWORD>(left);
                HANDLE handles[3] = {m_ioEvent, process, cancel};
                const DWORD r = WaitForMultipleObjects(cancel ? 3 : 2, handles, FALSE, wait);
                if (r == WAIT_OBJECT_0) break;  // 입출력 완료
                const Io why = r == WAIT_OBJECT_0 + 1 ? Io::ProcessExit : r == WAIT_OBJECT_0 + 2 ? Io::Cancelled : Io::Timeout;
                if (why == Io::ProcessExit && WaitForSingleObject(m_ioEvent, 200) == WAIT_OBJECT_0) break;  // 데이터가 먼저 도착
                CancelIoEx(pipe, &ov);
                GetOverlappedResult(pipe, &ov, &moved, TRUE);
                return why;
            }
            if (!GetOverlappedResult(pipe, &ov, &moved, FALSE) || moved == 0) return brokenPipe();
            p += moved;
            n -= moved;
        }
        return Io::Done;
    }

private:
    HANDLE m_ioEvent = nullptr;
};

// ================================================================== AlgoWorker
AlgoWorker::AlgoWorker(fs::path hostExe, fs::path dll, int id, const CancelToken* cancel)
    : m_host(std::make_unique<HostConnection>()), m_hostExe(std::move(hostExe)), m_dll(std::move(dll)), m_id(id), m_cancel(cancel) {}

AlgoWorker::~AlgoWorker() { shutdown(); }

bool AlgoWorker::running() const { return m_host->alive(); }

void AlgoWorker::kill() {
    if (m_host->process) {
        TerminateProcess(m_host->process, 0xDEAD);
        WaitForSingleObject(m_host->process, 2000);
    }
    m_host->close();
}

void AlgoWorker::shutdown() {
    if (m_host->alive() && m_host->pipe != INVALID_HANDLE_VALUE) {
        proto::Header quit{proto::kRequestMagic, static_cast<uint32_t>(proto::Request::Quit), 0};
        m_host->transfer(false, &quit, sizeof quit, monotonicMs() + 500, nullptr);
        WaitForSingleObject(m_host->process, 1000);
    }
    kill();
}

void AlgoWorker::start(int loadTimeoutMs) {
    kill();
    ++m_restarts;
    auto fail = [&](const std::string& why) {
        kill();
        return AlgorithmError(why);
    };

    // 1) 이름 있는 파이프를 만든다 (프로세스 번호 + 워커 번호 + 일련번호로 이름이 겹치지 않게)
    wchar_t pipeName[128];
    swprintf(pipeName, 128, L"\\\\.\\pipe\\fpeval-%lu-%d-%u", GetCurrentProcessId(), m_id, s_pipeCounter.fetch_add(1));
    m_host->pipe = CreateNamedPipeW(pipeName, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                    PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 1 << 20,
                                    1 << 20, 0, nullptr);
    if (m_host->pipe == INVALID_HANDLE_VALUE) throw fail("CreateNamedPipe failed (" + std::to_string(GetLastError()) + ")");

    // 2) 호스트 프로세스를 띄운다 (창 없이, Job 안에서 만든 뒤 실행 시작)
    std::wstring command = L"\"" + m_hostExe.wstring() + L"\" --pipe " + pipeName;
    PROCESS_INFORMATION info{};
    if (!createHostProcess(m_hostExe.wstring(), command, m_hostExe.parent_path().wstring(), info))
        throw fail("cannot start " + toUtf8(m_hostExe.filename()) + " (Win32 error " + std::to_string(GetLastError()) + ")");
    ResumeThread(info.hThread);
    CloseHandle(info.hThread);
    m_host->process = info.hProcess;

    // 3) 호스트가 파이프에 연결하기를 기다린다
    OVERLAPPED ov{};
    ResetEvent(m_host->ioEvent());
    ov.hEvent = m_host->ioEvent();
    if (!ConnectNamedPipe(m_host->pipe, &ov)) {
        const DWORD e = GetLastError();
        if (e == ERROR_IO_PENDING) {
            HANDLE handles[2] = {m_host->ioEvent(), m_host->process};
            if (WaitForMultipleObjects(2, handles, FALSE, 10000) != WAIT_OBJECT_0) {
                CancelIoEx(m_host->pipe, &ov);
                throw fail("algorithm host did not connect");
            }
        } else if (e != ERROR_PIPE_CONNECTED) {
            throw fail("ConnectNamedPipe failed (" + std::to_string(e) + ")");
        }
    }

    // 4) Hello: 호스트 안에서 DLL을 로드하게 한다
    proto::MessageWriter hello;
    hello << toUtf8(fs::absolute(m_dll));
    proto::Header header{proto::kRequestMagic, static_cast<uint32_t>(proto::Request::Hello), static_cast<uint32_t>(hello.bytes().size())};
    const double deadline = monotonicMs() + loadTimeoutMs;
    HANDLE cancel = m_cancel ? static_cast<HANDLE>(m_cancel->handle()) : nullptr;
    using Io = HostConnection::Io;
    if (m_host->transfer(false, &header, sizeof header, deadline, cancel) != Io::Done ||
        m_host->transfer(false, const_cast<uint8_t*>(hello.bytes().data()), static_cast<DWORD>(hello.bytes().size()), deadline,
                         cancel) != Io::Done)
        throw fail("cannot send request to the algorithm host");
    proto::Header replyHeader;
    const Io io = m_host->transfer(true, &replyHeader, sizeof replyHeader, deadline, cancel);
    if (io == Io::ProcessExit) throw fail("DLL load crashed the host: " + exitCodeText(m_host->exitCode()));
    if (io == Io::Timeout) throw fail("DLL load timed out (DllMain hangs?)");
    if (io != Io::Done) throw fail("no answer from algorithm host");
    std::vector<uint8_t> payload(replyHeader.length);
    if (replyHeader.magic != proto::kResponseMagic || replyHeader.length > (1u << 20) ||
        (replyHeader.length && m_host->transfer(true, payload.data(), replyHeader.length, deadline, cancel) != Io::Done))
        throw fail("protocol error while loading the DLL");
    proto::MessageReader in(payload.data(), payload.size());
    if (static_cast<proto::HostStatus>(replyHeader.type) != proto::HostStatus::Ok) {
        std::string why;
        in >> why;
        throw fail("cannot load DLL: " + (why.empty() ? std::string("unknown reason") : why));
    }
    uint32_t bits = 0;
    std::string exportStyle;
    in >> bits >> exportStyle;
    m_hostInfo = std::to_string(bits) + "-bit host, " + exportStyle;
}

AlgoWorker::Reply AlgoWorker::transact(proto::Request type, const std::vector<uint8_t>& request, int timeoutMs, CallRecord& record) {
    Reply reply;
    const double t0 = monotonicMs();
    if (!m_host->alive()) {
        record.status = CallStatus::HostError;
        record.detail = "algorithm host is not running";
        return reply;
    }
    HANDLE cancel = m_cancel ? static_cast<HANDLE>(m_cancel->handle()) : nullptr;
    const double deadline = t0 + timeoutMs;
    using Io = HostConnection::Io;

    // 요청 머리말 + 내용 보내기, 응답 머리말 받기
    proto::Header header{proto::kRequestMagic, static_cast<uint32_t>(type), static_cast<uint32_t>(request.size())};
    Io io = m_host->transfer(false, &header, sizeof header, deadline, cancel);
    if (io == Io::Done)  // WriteFile은 버퍼를 바꾸지 않는다
        io = m_host->transfer(false, const_cast<uint8_t*>(request.data()), static_cast<DWORD>(request.size()), deadline, cancel);
    proto::Header replyHeader{};
    if (io == Io::Done) io = m_host->transfer(true, &replyHeader, sizeof replyHeader, deadline, cancel);
    if (io == Io::Done) {
        if (replyHeader.magic != proto::kResponseMagic || replyHeader.length > proto::kMaxMessageBytes) {
            io = Io::Error;
        } else {
            reply.payload.resize(replyHeader.length);
            // 머리말이 왔다면 계산은 끝났다. 내용 전송에는 별도로 넉넉한 시간을 준다.
            if (replyHeader.length) io = m_host->transfer(true, reply.payload.data(), replyHeader.length, monotonicMs() + 5000, cancel);
        }
    }
    record.wallMs = monotonicMs() - t0;

    switch (io) {
        case Io::Done:
            reply.received = true;
            reply.hostStatus = static_cast<proto::HostStatus>(replyHeader.type);
            return reply;
        case Io::Timeout:
            record.status = CallStatus::Timeout;
            record.detail = "no result within " + std::to_string(timeoutMs) + " ms; process killed";
            break;
        case Io::Cancelled:
            record.status = CallStatus::Cancelled;
            record.detail = "cancelled by user";
            break;
        case Io::ProcessExit:
            record.status = CallStatus::Crash;
            record.detail = exitCodeText(m_host->exitCode());
            break;
        default:
            record.status = CallStatus::HostError;
            record.detail = "communication with the algorithm host failed";
            break;
    }
    kill();  // 상태를 믿을 수 없는 프로세스는 정리하고, 다음 호출 때 새로 띄운다
    return reply;
}

bool AlgoWorker::checkHostStatus(const Reply& reply, proto::MessageReader& in, CallRecord& record) {
    if (reply.hostStatus == proto::HostStatus::Exception) {
        // 알고리즘이 예외를 일으켰다: 종류와 위치를 기록한다 (호스트는 스스로 종료함)
        uint32_t fault = 0, rawCode = 0;
        std::string detail;
        in >> fault >> rawCode >> detail;
        const char* kind = "";
        if (static_cast<proto::Fault>(fault) == proto::Fault::GuardOverrunOutput) kind = "wrote past the end of an output buffer: ";
        if (static_cast<proto::Fault>(fault) == proto::Fault::GuardOverrunInput) kind = "read past the end of an input buffer: ";
        record.status = CallStatus::Crash;
        record.detail = kind + detail;
        kill();
        return false;
    }
    if (reply.hostStatus != proto::HostStatus::Ok) {
        record.status = CallStatus::HostError;
        record.detail = "host rejected the request";
        return false;
    }
    return true;
}

std::vector<uint8_t> AlgoWorker::extract(bool enroll, int iType, const GrayImage& image, int timeoutMs, ExtractRecord& record) {
    proto::MessageWriter request;
    request << static_cast<uint8_t>(enroll ? 0 : 1) << static_cast<int32_t>(iType) << static_cast<uint32_t>(image.width)
            << static_cast<uint32_t>(image.height) << proto::ByteView{image.pixels.data(), static_cast<uint32_t>(image.pixels.size())};
    const Reply reply = transact(proto::Request::Extract, request.bytes(), timeoutMs, record);
    if (!reply.received) return {};
    proto::MessageReader in(reply.payload.data(), reply.payload.size());
    if (!checkHostStatus(reply, in, record)) return {};

    int32_t ret = 0, size = 0, errorCode = 0;
    double algoMs = 0;
    uint32_t flags = 0;
    proto::ByteView tpl;
    in >> ret >> size >> errorCode >> record.message >> algoMs >> flags >> tpl;
    record.ret = ret, record.size = size, record.errorCode = errorCode, record.algoMs = algoMs, record.flags = flags;
    if (!in) {
        record.status = CallStatus::HostError;
        record.detail = "malformed response";
        return {};
    }
    // 판정: 성공 반환 + 심각한 불일치 없음 → OK
    const uint32_t serious = proto::kWroteBeyondSize | proto::kSizeInvalid | proto::kReturnInvalid | proto::kInputModified;
    record.detail = mismatchText(flags);
    if (ret == 1 && !(flags & serious)) record.status = CallStatus::Ok;
    else if (flags & serious) record.status = CallStatus::Mismatch;
    else record.status = CallStatus::Fail;
    if (!record.ok() || !tpl.data) return {};
    return std::vector<uint8_t>(tpl.data, tpl.data + tpl.size);
}

void AlgoWorker::compare(const std::vector<uint8_t>& enrollTemplate, const std::vector<uint8_t>& attemptTemplate, int timeoutMs,
                         CompareRecord& record) {
    proto::MessageWriter request;
    request << proto::ByteView{enrollTemplate.data(), static_cast<uint32_t>(enrollTemplate.size())}
            << proto::ByteView{attemptTemplate.data(), static_cast<uint32_t>(attemptTemplate.size())};
    const Reply reply = transact(proto::Request::Compare, request.bytes(), timeoutMs, record);
    if (!reply.received) return;
    proto::MessageReader in(reply.payload.data(), reply.payload.size());
    if (!checkHostStatus(reply, in, record)) return;

    int32_t ret = 0, errorCode = 0;
    double score = 0, algoMs = 0;
    uint32_t flags = 0;
    in >> ret >> score >> errorCode >> record.message >> algoMs >> flags;
    record.ret = ret, record.errorCode = errorCode, record.algoMs = algoMs, record.flags = flags;
    record.rawScore = score;
    // float 오차만 있는 셋째 자리 점수(0.800000012 → 0.8)는 의도한 값으로 맞춘다. 원래 값은 rawScore에 남는다.
    record.score = (score >= 0.0 && score <= 1.0 && !proto::hasExtraDecimals(score)) ? proto::roundScoreTo3(score) : score;
    if (!in) {
        record.status = CallStatus::HostError;
        record.detail = "malformed response";
        return;
    }
    // 소수 자릿수(kScorePrecision)는 여기서 판정하지 않고 평가 설정의 점수 정책에 맡긴다
    const uint32_t serious = proto::kReturnInvalid | proto::kScoreOutOfRange | proto::kInputModified;
    record.detail = mismatchText(flags);
    if (ret == 1 && !(flags & serious)) record.status = CallStatus::Ok;
    else if (flags & serious) record.status = CallStatus::Mismatch;
    else record.status = CallStatus::Fail;
}

fs::path AlgoWorker::findHostExecutable(int pointerBits) {
    const wchar_t* name = pointerBits == 32 ? L"AlgoHost32.exe" : L"AlgoHost64.exe";
    std::vector<fs::path> folders;
    wchar_t buffer[MAX_PATH * 4];
    if (DWORD n = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)))) folders.push_back(fs::path(std::wstring(buffer, n)).parent_path());
    if (DWORD n = GetEnvironmentVariableW(L"FPEVAL_HOST_DIR", buffer, static_cast<DWORD>(std::size(buffer)))) folders.emplace_back(std::wstring(buffer, n));
    for (const fs::path& folder : folders) {
        std::error_code ec;
        if (fs::exists(folder / name, ec)) return folder / name;
    }
    throw AlgorithmError(toUtf8(fs::path(name)) + " not found next to the evaluator (needed for " + std::to_string(pointerBits) +
                         "-bit DLLs)");
}

}  // namespace fpe

// AlgoHost: runs a K-NBTC (KISA) fingerprint DLL in an isolated process for the evaluator.
//
//   AlgoHost32.exe / AlgoHost64.exe --pipe <name>
//
// The evaluator creates the named pipe and starts one host per parallel worker. Every request is executed
// inside a structured-exception guard; buffers handed to the algorithm are followed by a no-access guard page
// so out-of-bounds reads/writes fault immediately instead of silently corrupting memory. After an exception
// the host reports the fault and exits (the process state is no longer trustworthy); the evaluator restarts it.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "eval/protocol.h"

namespace proto = fpe::proto;

namespace {

// ------------------------------------------------------------------------------------------- guarded memory
// A buffer whose last byte is immediately followed by a PAGE_NOACCESS zone.
class GuardedBuffer {
public:
    GuardedBuffer() = default;
    GuardedBuffer(const GuardedBuffer&) = delete;
    GuardedBuffer& operator=(const GuardedBuffer&) = delete;
    ~GuardedBuffer() { release(); }

    bool allocate(size_t size) {
        release();
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        page_ = si.dwPageSize;
        const size_t dataPages = (size + page_ - 1) / page_ + (size == 0 ? 1 : 0);
        guardBytes_ = kGuardPages * page_;
        total_ = dataPages * page_ + guardBytes_;
        base_ = static_cast<uint8_t*>(VirtualAlloc(nullptr, total_, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!base_) return false;
        DWORD old = 0;
        guard_ = base_ + dataPages * page_;
        if (!VirtualProtect(guard_, guardBytes_, PAGE_NOACCESS, &old)) return false;
        size_ = size;
        data_ = guard_ - size;
        return true;
    }
    void release() {
        if (base_) VirtualFree(base_, 0, MEM_RELEASE);
        base_ = data_ = guard_ = nullptr;
        size_ = total_ = 0;
    }
    uint8_t* data() const { return data_; }
    size_t size() const { return size_; }
    bool isGuardAddress(const void* p) const {
        auto a = reinterpret_cast<uintptr_t>(p), g = reinterpret_cast<uintptr_t>(guard_);
        return guard_ && a >= g && a < g + guardBytes_;
    }

private:
    uint8_t* base_ = nullptr;
    uint8_t* data_ = nullptr;
    uint8_t* guard_ = nullptr;
    size_t size_ = 0, total_ = 0, page_ = 4096, guardBytes_ = 0;
    static constexpr size_t kGuardPages = 16;  // 64 KB no-access zone catches overruns that skip ahead
};

// ------------------------------------------------------------------------------------------- algorithm entry
using ExtractCdecl = int(__cdecl*)(int, unsigned char*, unsigned char*, int*, int*, char*);
using CompareCdecl = int(__cdecl*)(unsigned char*, unsigned char*, double*, int*, char*);
using ExtractStd = int(__stdcall*)(int, unsigned char*, unsigned char*, int*, int*, char*);
using CompareStd = int(__stdcall*)(unsigned char*, unsigned char*, double*, int*, char*);

struct Algorithm {
    HMODULE module = nullptr;
    void* enroll = nullptr;
    void* attempt = nullptr;
    void* compare = nullptr;
    bool stdcallNames = false;  // found as decorated x86 __stdcall exports (_Name@N)
};
Algorithm g_alg;

// Exception information captured by the SEH filter.
struct FaultInfo {
    DWORD code = 0;
    const void* address = nullptr;  // data address for access violations
    bool write = false;
};
FaultInfo g_fault;

int sehFilter(EXCEPTION_POINTERS* ep) {
    g_fault.code = ep->ExceptionRecord->ExceptionCode;
    g_fault.address = nullptr;
    if ((g_fault.code == EXCEPTION_ACCESS_VIOLATION || g_fault.code == EXCEPTION_IN_PAGE_ERROR) &&
        ep->ExceptionRecord->NumberParameters >= 2) {
        g_fault.write = ep->ExceptionRecord->ExceptionInformation[0] == 1;
        g_fault.address = reinterpret_cast<const void*>(ep->ExceptionRecord->ExceptionInformation[1]);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

// These wrappers hold no C++ objects, so they can use __try/__except. Return false if an exception occurred.
bool guardedExtract(void* fn, bool stdcallConv, int iType, unsigned char* img, unsigned char* out, int* size, int* code,
                    char* msg, int* ret) {
    __try {
        *ret = stdcallConv ? reinterpret_cast<ExtractStd>(fn)(iType, img, out, size, code, msg)
                           : reinterpret_cast<ExtractCdecl>(fn)(iType, img, out, size, code, msg);
        return true;
    } __except (sehFilter(GetExceptionInformation())) {
        return false;
    }
}

bool guardedCompare(void* fn, bool stdcallConv, unsigned char* a, unsigned char* b, double* score, int* code, char* msg,
                    int* ret) {
    __try {
        *ret = stdcallConv ? reinterpret_cast<CompareStd>(fn)(a, b, score, code, msg)
                           : reinterpret_cast<CompareCdecl>(fn)(a, b, score, code, msg);
        return true;
    } __except (sehFilter(GetExceptionInformation())) {
        return false;
    }
}

// ------------------------------------------------------------------------------------------- pipe I/O
HANDLE g_pipe = INVALID_HANDLE_VALUE;

bool readExact(void* dst, size_t n) {
    auto* p = static_cast<uint8_t*>(dst);
    while (n > 0) {
        DWORD got = 0;
        DWORD chunk = static_cast<DWORD>(n > (1u << 30) ? (1u << 30) : n);
        if (!ReadFile(g_pipe, p, chunk, &got, nullptr) || got == 0) return false;
        p += got;
        n -= got;
    }
    return true;
}

bool writeExact(const void* src, size_t n) {
    const auto* p = static_cast<const uint8_t*>(src);
    while (n > 0) {
        DWORD put = 0;
        DWORD chunk = static_cast<DWORD>(n > (1u << 30) ? (1u << 30) : n);
        if (!WriteFile(g_pipe, p, chunk, &put, nullptr) || put == 0) return false;
        p += put;
        n -= put;
    }
    return true;
}

bool sendResponse(proto::HostStatus st, const std::vector<uint8_t>& payload) {
    proto::Header h{proto::kResponseMagic, static_cast<uint32_t>(st), static_cast<uint32_t>(payload.size())};
    return writeExact(&h, sizeof h) && (payload.empty() || writeExact(payload.data(), payload.size()));
}

double nowMs() {
    static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return 1000.0 * static_cast<double>(c.QuadPart) / static_cast<double>(freq.QuadPart);
}

std::string utf16ToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}
std::wstring utf8ToUtf16(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

// Message buffer -> string, flagging a missing terminator. The algorithm's message encoding is unknown
// (sample DLLs use the Korean ANSI code page), so it is converted from the active code page to UTF-8.
std::string takeMessage(const uint8_t* msg, uint32_t* flags) {
    const void* nul = std::memchr(msg, 0, proto::kErrorMessageBytes);
    size_t n = nul ? static_cast<const uint8_t*>(nul) - msg : proto::kErrorMessageBytes;
    if (!nul) *flags |= proto::kMessageUnterminated;
    if (n == 0) return {};
    int wn = MultiByteToWideChar(CP_ACP, 0, reinterpret_cast<const char*>(msg), static_cast<int>(n), nullptr, 0);
    std::wstring w(wn, L'\0');
    MultiByteToWideChar(CP_ACP, 0, reinterpret_cast<const char*>(msg), static_cast<int>(n), w.data(), wn);
    return utf16ToUtf8(w);
}

[[noreturn]] void reportFaultAndExit(const GuardedBuffer* outputs[], int nOut, const GuardedBuffer* inputs[], int nIn) {
    proto::Fault f = proto::Fault::Unknown;
    std::string detail;
    switch (g_fault.code) {
        case EXCEPTION_ACCESS_VIOLATION: {
            f = proto::Fault::AccessViolation;
            for (int i = 0; i < nOut; ++i)
                if (outputs[i] && outputs[i]->isGuardAddress(g_fault.address)) f = proto::Fault::GuardOverrunOutput;
            for (int i = 0; i < nIn; ++i)
                if (inputs[i] && inputs[i]->isGuardAddress(g_fault.address)) f = proto::Fault::GuardOverrunInput;
            char buf[128];
            std::snprintf(buf, sizeof buf, "access violation (%s at %p)", g_fault.write ? "write" : "read",
                          g_fault.address);
            detail = buf;
            break;
        }
        case EXCEPTION_STACK_OVERFLOW: f = proto::Fault::StackOverflow; detail = "stack overflow"; break;
        case 0xE06D7363: f = proto::Fault::CppException; detail = "uncaught C++ exception"; break;
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_PRIV_INSTRUCTION: f = proto::Fault::IllegalInstruction; detail = "illegal instruction"; break;
        case EXCEPTION_INT_DIVIDE_BY_ZERO: f = proto::Fault::DivideByZero; detail = "integer divide by zero"; break;
        default: {
            char buf[64];
            std::snprintf(buf, sizeof buf, "structured exception 0x%08lX", static_cast<unsigned long>(g_fault.code));
            detail = buf;
        }
    }
    proto::Writer w;
    w.u32(static_cast<uint32_t>(f));
    w.u32(g_fault.code);
    w.str(detail);
    sendResponse(proto::HostStatus::Exception, w.data());
    FlushFileBuffers(g_pipe);
    TerminateProcess(GetCurrentProcess(), 3);
    std::abort();
}

// ------------------------------------------------------------------------------------------- handlers
void* findExport(const char* name, int argBytes, bool* isStd) {
    if (void* p = reinterpret_cast<void*>(GetProcAddress(g_alg.module, name))) return *isStd = false, p;
    char dec[64];
    std::snprintf(dec, sizeof dec, "_%s@%d", name, argBytes);
    if (void* p = reinterpret_cast<void*>(GetProcAddress(g_alg.module, dec))) return *isStd = true, p;
    std::snprintf(dec, sizeof dec, "%s@%d", name, argBytes);
    if (void* p = reinterpret_cast<void*>(GetProcAddress(g_alg.module, dec))) return *isStd = true, p;
    return nullptr;
}

void handleHello(proto::Reader& rd) {
    std::string path = rd.str();
    proto::Writer w;
    if (!rd.ok()) { sendResponse(proto::HostStatus::BadRequest, {}); return; }
    // Load with the DLL's own directory first in the search path (its dependencies usually live next to it).
    std::wstring wpath = utf8ToUtf16(path);
    g_alg.module = LoadLibraryExW(wpath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!g_alg.module) {
        char buf[128];
        std::snprintf(buf, sizeof buf, "LoadLibrary failed (Win32 error %lu)", static_cast<unsigned long>(GetLastError()));
        w.str(buf);
        sendResponse(proto::HostStatus::LoadFailed, w.data());
        return;
    }
    const int pa = static_cast<int>(sizeof(void*));
    bool s1 = false, s2 = false, s3 = false;
    g_alg.enroll = findExport("KISA_Enroll", 6 * pa, &s1);
    g_alg.attempt = findExport("KISA_Attempt", 6 * pa, &s2);
    g_alg.compare = findExport("KISA_Compare", 5 * pa, &s3);
    if (!g_alg.enroll || !g_alg.attempt || !g_alg.compare) {
        std::string miss = "missing export(s):";
        if (!g_alg.enroll) miss += " KISA_Enroll";
        if (!g_alg.attempt) miss += " KISA_Attempt";
        if (!g_alg.compare) miss += " KISA_Compare";
        w.str(miss);
        sendResponse(proto::HostStatus::LoadFailed, w.data());
        return;
    }
    g_alg.stdcallNames = s1 || s2 || s3;
    w.u32(static_cast<uint32_t>(8 * sizeof(void*)));
    w.str(g_alg.stdcallNames ? "exports: decorated __stdcall" : "exports: undecorated (cdecl)");
    sendResponse(proto::HostStatus::Ok, w.data());
}

void handleExtract(proto::Reader& rd) {
    const uint8_t kind = rd.u8();
    const int32_t iType = rd.i32();
    const uint32_t w = rd.u32(), h = rd.u32();
    uint32_t n = 0;
    const uint8_t* pix = rd.bytes(&n);
    if (!rd.ok() || n != static_cast<uint64_t>(w) * h || kind > 1) { sendResponse(proto::HostStatus::BadRequest, {}); return; }

    static GuardedBuffer image, out, msg;
    if (image.size() != n && !image.allocate(n)) { sendResponse(proto::HostStatus::BadRequest, {}); return; }
    if (!out.data() && !out.allocate(proto::kMaxTemplateBytes)) { sendResponse(proto::HostStatus::BadRequest, {}); return; }
    if (!msg.data() && !msg.allocate(proto::kErrorMessageBytes)) { sendResponse(proto::HostStatus::BadRequest, {}); return; }
    std::memcpy(image.data(), pix, n);
    std::memset(out.data(), 0xCD, out.size());
    std::memset(msg.data(), 0xCD, msg.size());
    int size = -1, code = 0, ret = 0;

    const double t0 = nowMs();
    const bool ok = guardedExtract(kind == 0 ? g_alg.enroll : g_alg.attempt, g_alg.stdcallNames, iType, image.data(),
                                   out.data(), &size, &code, reinterpret_cast<char*>(msg.data()), &ret);
    const double ms = nowMs() - t0;
    if (!ok) {
        const GuardedBuffer* outs[] = {&out, &msg};
        const GuardedBuffer* ins[] = {&image};
        reportFaultAndExit(outs, 2, ins, 1);
    }

    uint32_t flags = 0;
    if (ret != 1 && ret > 0) flags |= proto::kReturnInvalid;
    const bool success = ret == 1;
    if (success && (size <= 0 || size >= proto::kMaxTemplateBytes)) flags |= proto::kSizeInvalid;
    if (success && !(flags & proto::kSizeInvalid)) {
        // last byte that differs from the canary must lie within the reported size
        size_t last = out.size();
        while (last > 0 && out.data()[last - 1] == 0xCD) --last;
        if (last > static_cast<size_t>(size)) flags |= proto::kWroteBeyondSize;
    }
    if (std::memcmp(image.data(), pix, n) != 0) flags |= proto::kInputModified;
    std::string message = takeMessage(msg.data(), &flags);

    proto::Writer wr;
    wr.i32(ret);
    wr.i32(size);
    wr.i32(code);
    wr.str(message);
    wr.f64(ms);
    wr.u32(flags);
    const bool sendTpl = success && !(flags & proto::kSizeInvalid);
    wr.bytes(out.data(), sendTpl ? static_cast<size_t>(size) : 0);
    sendResponse(proto::HostStatus::Ok, wr.data());
}

void handleCompare(proto::Reader& rd) {
    uint32_t na = 0, nb = 0;
    const uint8_t* a = rd.bytes(&na);
    const uint8_t* b = rd.bytes(&nb);
    if (!rd.ok() || !a || !b) { sendResponse(proto::HostStatus::BadRequest, {}); return; }
    // Each template sits at the end of its own guarded buffer: reading beyond the template's size faults.
    static GuardedBuffer ta, tb, msg;
    if (ta.size() != na && !ta.allocate(na)) { sendResponse(proto::HostStatus::BadRequest, {}); return; }
    if (tb.size() != nb && !tb.allocate(nb)) { sendResponse(proto::HostStatus::BadRequest, {}); return; }
    if (!msg.data() && !msg.allocate(proto::kErrorMessageBytes)) { sendResponse(proto::HostStatus::BadRequest, {}); return; }
    std::memcpy(ta.data(), a, na);
    std::memcpy(tb.data(), b, nb);
    std::memset(msg.data(), 0xCD, msg.size());
    double score = std::nan("");
    int code = 0, ret = 0;

    const double t0 = nowMs();
    const bool ok = guardedCompare(g_alg.compare, g_alg.stdcallNames, ta.data(), tb.data(), &score, &code,
                                   reinterpret_cast<char*>(msg.data()), &ret);
    const double ms = nowMs() - t0;
    if (!ok) {
        const GuardedBuffer* outs[] = {&msg};
        const GuardedBuffer* ins[] = {&ta, &tb};
        reportFaultAndExit(outs, 1, ins, 2);
    }

    uint32_t flags = 0;
    if (ret != 1 && ret > 0) flags |= proto::kReturnInvalid;
    if (ret == 1) {
        if (!(score >= 0.0 && score <= 1.0)) flags |= proto::kScoreOutOfRange;
        else if (std::fabs(score * 1000.0 - std::round(score * 1000.0)) > 1e-6) flags |= proto::kScorePrecision;
    }
    if (std::memcmp(ta.data(), a, na) != 0 || std::memcmp(tb.data(), b, nb) != 0) flags |= proto::kInputModified;
    std::string message = takeMessage(msg.data(), &flags);

    proto::Writer wr;
    wr.i32(ret);
    wr.f64(score);
    wr.i32(code);
    wr.str(message);
    wr.f64(ms);
    wr.u32(flags);
    sendResponse(proto::HostStatus::Ok, wr.data());
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    // Never show Windows error / crash dialogs: a crashing algorithm must not block an unattended evaluation.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

    std::wstring pipeName;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::wstring(argv[i]) == L"--pipe") pipeName = argv[i + 1];
    if (pipeName.empty()) {
        std::fprintf(stderr, "usage: AlgoHost --pipe <name>\n");
        return 2;
    }
    for (int tries = 0; tries < 200; ++tries) {
        g_pipe = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (g_pipe != INVALID_HANDLE_VALUE) break;
        if (GetLastError() == ERROR_PIPE_BUSY) WaitNamedPipeW(pipeName.c_str(), 100);
        else Sleep(10);
    }
    if (g_pipe == INVALID_HANDLE_VALUE) return 3;

    std::vector<uint8_t> payload;
    for (;;) {
        proto::Header h;
        if (!readExact(&h, sizeof h) || h.magic != proto::kRequestMagic) break;
        if (h.length > 64u * 1024 * 1024) break;
        payload.resize(h.length);
        if (h.length && !readExact(payload.data(), h.length)) break;
        proto::Reader rd(payload.data(), payload.size());
        switch (static_cast<proto::Request>(h.type)) {
            case proto::Request::Hello: handleHello(rd); break;
            case proto::Request::Extract:
                if (!g_alg.module) sendResponse(proto::HostStatus::BadRequest, {});
                else handleExtract(rd);
                break;
            case proto::Request::Compare:
                if (!g_alg.module) sendResponse(proto::HostStatus::BadRequest, {});
                else handleCompare(rd);
                break;
            case proto::Request::Quit: return 0;
            default: sendResponse(proto::HostStatus::BadRequest, {}); break;
        }
    }
    return 0;
}

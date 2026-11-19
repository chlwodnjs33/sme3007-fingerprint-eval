#include "AlgorithmHost.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "SafeCall.h"

namespace proto = fpe::proto;

namespace {
std::wstring utf8ToUtf16(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string utf16ToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

double nowMs() {
    static const LARGE_INTEGER frequency = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return 1000.0 * static_cast<double>(counter.QuadPart) / static_cast<double>(frequency.QuadPart);
}

// 오류 메시지 버퍼 → 문자열. 256바이트 안에 끝(NUL)이 없으면 불일치로 표시한다.
// 알고리즘 메시지의 인코딩은 알 수 없다 (예제 DLL은 한글 ANSI 코드 페이지) → ANSI로 보고 UTF-8로 바꾼다.
std::string takeMessage(const uint8_t* message, uint32_t& flags) {
    const void* end = std::memchr(message, 0, proto::kErrorMessageBytes);
    const size_t length = end ? static_cast<const uint8_t*>(end) - message : proto::kErrorMessageBytes;
    if (!end) flags |= proto::kMessageUnterminated;
    if (length == 0) return {};
    const int n = MultiByteToWideChar(CP_ACP, 0, reinterpret_cast<const char*>(message), static_cast<int>(length), nullptr, 0);
    std::wstring wide(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, reinterpret_cast<const char*>(message), static_cast<int>(length), wide.data(), n);
    return utf16ToUtf8(wide);
}

constexpr uint8_t kCanary = 0xCD;  // 출력 버퍼를 미리 채워 두는 값 (어디까지 썼는지 알아내기 위해)
}  // namespace

AlgorithmHost::~AlgorithmHost() {
    if (m_module) FreeLibrary(static_cast<HMODULE>(m_module));
}

int AlgorithmHost::run() {
    std::vector<uint8_t> payload;
    for (;;) {
        proto::Header header;
        if (!m_channel.read(&header, sizeof header) || header.magic != proto::kRequestMagic) break;
        if (header.length > proto::kMaxMessageBytes) break;
        payload.resize(header.length);
        if (header.length && !m_channel.read(payload.data(), header.length)) break;
        proto::MessageReader in(payload.data(), payload.size());
        switch (static_cast<proto::Request>(header.type)) {
            case proto::Request::Hello: handleHello(in); break;
            case proto::Request::Extract:
                if (m_module) handleExtract(in);
                else reject();
                break;
            case proto::Request::Compare:
                if (m_module) handleCompare(in);
                else reject();
                break;
            case proto::Request::Quit: return 0;
            default: reject(); break;
        }
    }
    return 0;
}

void* AlgorithmHost::findExport(const char* name, int argumentBytes, bool* decorated) const {
    HMODULE module = static_cast<HMODULE>(m_module);
    *decorated = false;
    if (void* p = reinterpret_cast<void*>(GetProcAddress(module, name))) return p;
    char decoratedName[64];
    std::snprintf(decoratedName, sizeof decoratedName, "_%s@%d", name, argumentBytes);
    *decorated = true;
    if (void* p = reinterpret_cast<void*>(GetProcAddress(module, decoratedName))) return p;
    std::snprintf(decoratedName, sizeof decoratedName, "%s@%d", name, argumentBytes);
    if (void* p = reinterpret_cast<void*>(GetProcAddress(module, decoratedName))) return p;
    *decorated = false;
    return nullptr;
}

void AlgorithmHost::handleHello(proto::MessageReader& in) {
    std::string path;
    in >> path;
    if (!in) return reject();
    proto::MessageWriter out;
    // DLL 폴더를 먼저 검색하도록 로드한다 (DLL이 쓰는 다른 DLL은 보통 같은 폴더에 있다)
    m_module = LoadLibraryExW(utf8ToUtf16(path).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m_module) {
        char text[128];
        std::snprintf(text, sizeof text, "LoadLibrary failed (Win32 error %lu)", static_cast<unsigned long>(GetLastError()));
        out << std::string(text);
        m_channel.send(proto::HostStatus::LoadFailed, out.bytes());
        return;
    }
    const int pointerSize = static_cast<int>(sizeof(void*));
    bool decorated1 = false, decorated2 = false, decorated3 = false;
    m_enroll = findExport("KISA_Enroll", 6 * pointerSize, &decorated1);
    m_attempt = findExport("KISA_Attempt", 6 * pointerSize, &decorated2);
    m_compare = findExport("KISA_Compare", 5 * pointerSize, &decorated3);
    if (!m_enroll || !m_attempt || !m_compare) {
        std::string missing = "missing export(s):";
        if (!m_enroll) missing += " KISA_Enroll";
        if (!m_attempt) missing += " KISA_Attempt";
        if (!m_compare) missing += " KISA_Compare";
        out << missing;
        m_channel.send(proto::HostStatus::LoadFailed, out.bytes());
        return;
    }
    m_stdcall = decorated1 || decorated2 || decorated3;
    out << static_cast<uint32_t>(8 * sizeof(void*))
        << std::string(m_stdcall ? "exports: decorated __stdcall" : "exports: undecorated (cdecl)");
    m_channel.send(proto::HostStatus::Ok, out.bytes());
}

void AlgorithmHost::handleExtract(proto::MessageReader& in) {
    uint8_t kind = 0;
    int32_t iType = 0;
    uint32_t width = 0, height = 0;
    proto::ByteView pixels;
    in >> kind >> iType >> width >> height >> pixels;
    if (!in || pixels.size != static_cast<uint64_t>(width) * height || kind > 1) return reject();

    // 버퍼 준비: 영상 복사, 출력 버퍼는 표시값으로 채운다
    if (m_image.size() != pixels.size && !m_image.allocate(pixels.size)) return reject();
    if (!m_template.data() && !m_template.allocate(proto::kMaxTemplateBytes)) return reject();
    if (!m_extractMessage.data() && !m_extractMessage.allocate(proto::kErrorMessageBytes)) return reject();
    std::memcpy(m_image.data(), pixels.data, pixels.size);
    std::memset(m_template.data(), kCanary, m_template.size());
    std::memset(m_extractMessage.data(), kCanary, m_extractMessage.size());

    int size = -1, errorCode = 0, ret = 0;
    const double t0 = nowMs();
    const bool returned = safeExtract(kind == 0 ? m_enroll : m_attempt, m_stdcall, iType, m_image.data(), m_template.data(), &size,
                                      &errorCode, reinterpret_cast<char*>(m_extractMessage.data()), &ret);
    const double ms = nowMs() - t0;
    if (!returned) {
        const GuardedBuffer* outputs[] = {&m_template, &m_extractMessage};
        const GuardedBuffer* inputs[] = {&m_image};
        reportFaultAndExit(outputs, 2, inputs, 1);
    }

    // 출력 검사 (명세: 알고리즘 출력과 동작 불일치)
    uint32_t flags = 0;
    if (ret != 1 && ret > 0) flags |= proto::kReturnInvalid;
    const bool success = ret == 1;
    if (success && (size <= 0 || size >= proto::kMaxTemplateBytes)) flags |= proto::kSizeInvalid;
    if (success && !(flags & proto::kSizeInvalid)) {
        // 표시값이 바뀐 마지막 바이트는 알려 준 크기 안에 있어야 한다
        size_t lastWritten = m_template.size();
        while (lastWritten > 0 && m_template.data()[lastWritten - 1] == kCanary) --lastWritten;
        if (lastWritten > static_cast<size_t>(size)) flags |= proto::kWroteBeyondSize;
    }
    if (std::memcmp(m_image.data(), pixels.data, pixels.size) != 0) flags |= proto::kInputModified;
    const std::string message = takeMessage(m_extractMessage.data(), flags);

    const bool sendTemplate = success && !(flags & proto::kSizeInvalid);
    proto::MessageWriter out;
    out << static_cast<int32_t>(ret) << static_cast<int32_t>(size) << static_cast<int32_t>(errorCode) << message << ms << flags
        << proto::ByteView{m_template.data(), sendTemplate ? static_cast<uint32_t>(size) : 0u};
    m_channel.send(proto::HostStatus::Ok, out.bytes());
}

void AlgorithmHost::handleCompare(proto::MessageReader& in) {
    proto::ByteView enrollTpl, attemptTpl;
    in >> enrollTpl >> attemptTpl;
    if (!in || !enrollTpl.data || !attemptTpl.data) return reject();

    // 템플릿마다 자기 크기의 보호 버퍼에 넣는다: 템플릿 크기를 넘어 읽으면 바로 예외
    if (m_enrollTemplate.size() != enrollTpl.size && !m_enrollTemplate.allocate(enrollTpl.size)) return reject();
    if (m_attemptTemplate.size() != attemptTpl.size && !m_attemptTemplate.allocate(attemptTpl.size)) return reject();
    if (!m_compareMessage.data() && !m_compareMessage.allocate(proto::kErrorMessageBytes)) return reject();
    std::memcpy(m_enrollTemplate.data(), enrollTpl.data, enrollTpl.size);
    std::memcpy(m_attemptTemplate.data(), attemptTpl.data, attemptTpl.size);
    std::memset(m_compareMessage.data(), kCanary, m_compareMessage.size());

    double score = std::nan("");
    int errorCode = 0, ret = 0;
    const double t0 = nowMs();
    const bool returned = safeCompare(m_compare, m_stdcall, m_enrollTemplate.data(), m_attemptTemplate.data(), &score, &errorCode,
                                      reinterpret_cast<char*>(m_compareMessage.data()), &ret);
    const double ms = nowMs() - t0;
    if (!returned) {
        const GuardedBuffer* outputs[] = {&m_compareMessage};
        const GuardedBuffer* inputs[] = {&m_enrollTemplate, &m_attemptTemplate};
        reportFaultAndExit(outputs, 1, inputs, 2);
    }

    // 점수 검사: [0, 1] 범위, 소수 셋째 자리까지
    uint32_t flags = 0;
    if (ret != 1 && ret > 0) flags |= proto::kReturnInvalid;
    if (ret == 1) {
        if (!(score >= 0.0 && score <= 1.0)) flags |= proto::kScoreOutOfRange;
        else if (std::fabs(score * 1000.0 - std::round(score * 1000.0)) > 1e-6) flags |= proto::kScorePrecision;
    }
    if (std::memcmp(m_enrollTemplate.data(), enrollTpl.data, enrollTpl.size) != 0 ||
        std::memcmp(m_attemptTemplate.data(), attemptTpl.data, attemptTpl.size) != 0)
        flags |= proto::kInputModified;
    const std::string message = takeMessage(m_compareMessage.data(), flags);

    proto::MessageWriter out;
    out << static_cast<int32_t>(ret) << score << static_cast<int32_t>(errorCode) << message << ms << flags;
    m_channel.send(proto::HostStatus::Ok, out.bytes());
}

void AlgorithmHost::reportFaultAndExit(const GuardedBuffer* outputs[], int outputCount, const GuardedBuffer* inputs[], int inputCount) {
    const FaultInfo& fault = lastFault();
    proto::Fault kind = proto::Fault::Unknown;
    char detail[128];
    switch (fault.code) {
        case EXCEPTION_ACCESS_VIOLATION:
            kind = proto::Fault::AccessViolation;
            for (int i = 0; i < outputCount; ++i)
                if (outputs[i]->isGuardAddress(fault.address)) kind = proto::Fault::GuardOverrunOutput;
            for (int i = 0; i < inputCount; ++i)
                if (inputs[i]->isGuardAddress(fault.address)) kind = proto::Fault::GuardOverrunInput;
            std::snprintf(detail, sizeof detail, "access violation (%s at %p)", fault.write ? "write" : "read", fault.address);
            break;
        case EXCEPTION_STACK_OVERFLOW:
            kind = proto::Fault::StackOverflow;
            std::snprintf(detail, sizeof detail, "stack overflow");
            break;
        case 0xE06D7363:  // Visual C++ 예외 (throw)
            kind = proto::Fault::CppException;
            std::snprintf(detail, sizeof detail, "uncaught C++ exception");
            break;
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_PRIV_INSTRUCTION:
            kind = proto::Fault::IllegalInstruction;
            std::snprintf(detail, sizeof detail, "illegal instruction");
            break;
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
            kind = proto::Fault::DivideByZero;
            std::snprintf(detail, sizeof detail, "integer divide by zero");
            break;
        default: std::snprintf(detail, sizeof detail, "structured exception 0x%08lX", fault.code);
    }
    proto::MessageWriter out;
    out << static_cast<uint32_t>(kind) << static_cast<uint32_t>(fault.code) << std::string(detail);
    m_channel.send(proto::HostStatus::Exception, out.bytes());
    m_channel.flush();
    TerminateProcess(GetCurrentProcess(), 3);
    std::abort();
}

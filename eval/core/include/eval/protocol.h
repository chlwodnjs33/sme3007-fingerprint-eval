// Wire protocol between the evaluator and AlgoHost (one request -> one response over a duplex named pipe).
// All integers are little-endian. Shared by the host (x86/x64) and the evaluator core.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace fpe::proto {

constexpr uint32_t kRequestMagic = 0x51525046;   // "FPRQ"
constexpr uint32_t kResponseMagic = 0x53525046;  // "FPRS"
constexpr int kMaxTemplateBytes = 1000000;       // K-NBTC limit (template must be smaller)
constexpr int kErrorMessageBytes = 256;

enum class Request : uint32_t { Hello = 1, Extract = 2, Compare = 3, Quit = 4 };

// Response status of the host itself (not of the algorithm call).
enum class HostStatus : uint32_t {
    Ok = 0,           // the algorithm function returned (its own return code is in the payload)
    Exception = 1,    // structured exception inside the algorithm (access violation, guard page, C++ throw ...)
    LoadFailed = 2,   // DLL could not be loaded or required exports are missing
    BadRequest = 3,   // malformed request
};

// Behaviour mismatches detected by the host around a successful call ("알고리즘 출력과 동작 불일치").
enum MismatchFlag : uint32_t {
    kWroteBeyondSize = 1u << 0,   // bytes after the reported template size were modified
    kSizeInvalid = 1u << 1,       // success but size <= 0 or >= 1,000,000
    kReturnInvalid = 1u << 2,     // return value other than 1 (success) or <= 0 (failure)
    kMessageUnterminated = 1u << 3,  // error message not NUL-terminated within 256 bytes
    kScoreOutOfRange = 1u << 4,   // score NaN or outside [0, 1]
    kScorePrecision = 1u << 5,    // score has more than 3 decimal places
    kInputModified = 1u << 6,     // algorithm modified its input buffer (image or template)
};

// Exception detail codes (payload of HostStatus::Exception).
enum class Fault : uint32_t { Unknown = 0, AccessViolation = 1, GuardOverrunOutput = 2, GuardOverrunInput = 3,
                              StackOverflow = 4, CppException = 5, IllegalInstruction = 6, DivideByZero = 7 };

struct Header {
    uint32_t magic = 0;
    uint32_t type = 0;     // Request (requests) or HostStatus (responses)
    uint32_t length = 0;   // payload bytes
};

// ---- payload helpers -----------------------------------------------------------------------------
class Writer {
public:
    void u8(uint8_t v) { b_.push_back(v); }
    void u32(uint32_t v) { raw(&v, 4); }
    void i32(int32_t v) { raw(&v, 4); }
    void f64(double v) { raw(&v, 8); }
    void bytes(const void* p, size_t n) { u32(static_cast<uint32_t>(n)); raw(p, n); }
    void str(const std::string& s) { bytes(s.data(), s.size()); }
    void raw(const void* p, size_t n) {
        const auto* c = static_cast<const uint8_t*>(p);
        b_.insert(b_.end(), c, c + n);
    }
    const std::vector<uint8_t>& data() const { return b_; }
    std::vector<uint8_t>& data() { return b_; }

private:
    std::vector<uint8_t> b_;
};

class Reader {
public:
    Reader(const uint8_t* p, size_t n) : p_(p), n_(n) {}
    bool ok() const { return ok_; }
    uint8_t u8() { uint8_t v = 0; raw(&v, 1); return v; }
    uint32_t u32() { uint32_t v = 0; raw(&v, 4); return v; }
    int32_t i32() { int32_t v = 0; raw(&v, 4); return v; }
    double f64() { double v = 0; raw(&v, 8); return v; }
    // returns a view into the buffer (valid while the buffer lives)
    const uint8_t* bytes(uint32_t* len) {
        *len = u32();
        if (!ok_ || *len > n_ - i_) { ok_ = false; *len = 0; return nullptr; }
        const uint8_t* q = p_ + i_;
        i_ += *len;
        return q;
    }
    std::string str() {
        uint32_t n = 0;
        const uint8_t* q = bytes(&n);
        return q ? std::string(reinterpret_cast<const char*>(q), n) : std::string();
    }

private:
    void raw(void* dst, size_t n) {
        if (!ok_ || n > n_ - i_) { ok_ = false; std::memset(dst, 0, n); return; }
        std::memcpy(dst, p_ + i_, n);
        i_ += n;
    }
    const uint8_t* p_;
    size_t n_, i_ = 0;
    bool ok_ = true;
};

// Extract (Enroll/Attempt) request: u8 kind (0 enroll, 1 attempt) | i32 iType | u32 w | u32 h | bytes image
// Extract response (Ok):  i32 ret | i32 size | i32 errorCode | str message | f64 ms | u32 flags | bytes template
// Compare request:  bytes enrollTemplate | bytes attemptTemplate
// Compare response (Ok):  i32 ret | f64 score | i32 errorCode | str message | f64 ms | u32 flags
// Exception response:     u32 Fault | u32 rawCode | str detail
// Hello request: str dllPathUtf8.  Hello response (Ok): u32 pointerBits | str info

}  // namespace fpe::proto

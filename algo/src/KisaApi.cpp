// K-NBTC fingerprint performance-test DLL interface
// ("생체인식시스템 시험·인증 안내서" 25.11, pp.26-29).
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>

#include "fp/fpalgo.h"

#define KISADLL extern "C" __declspec(dllexport)

namespace {
constexpr int kMaxTemplate = 1000000;

enum ErrorCode { kOk = 0, kBadArgument = 1, kUnknownType = 2, kExtractFailed = 3,
                 kTemplateTooLarge = 4, kBadTemplate = 5, kInternal = 99 };

void setError(int* code, char* msg, int c, const char* text) {
    if (code) *code = c;
    if (msg) {
        std::snprintf(msg, 256, "%s", text);
    }
}

int extractCommon(int iType, unsigned char* pImage, unsigned char* pOut, int* piSize, int* piErrorCode,
                  char* arErrorMessage) {
    try {
        setError(piErrorCode, arErrorMessage, kOk, "OK");
        if (!pImage || !pOut || !piSize) {
            setError(piErrorCode, arErrorMessage, kBadArgument, "null argument");
            return 0;
        }
        const fp::Profile* prof = fp::findProfile(iType);
        if (!prof) {
            setError(piErrorCode, arErrorMessage, kUnknownType, "unsupported iType");
            return 0;
        }
        fp::Template t;
        if (!fp::extract(pImage, prof->width, prof->height, fp::paramsForType(fp::defaultParams(), iType), t)) {
            setError(piErrorCode, arErrorMessage, kExtractFailed, "feature extraction failed");
            return 0;
        }
        std::vector<uint8_t> bytes = fp::serialize(t);
        if (bytes.size() >= static_cast<size_t>(kMaxTemplate)) {
            setError(piErrorCode, arErrorMessage, kTemplateTooLarge, "template too large");
            return 0;
        }
        std::memcpy(pOut, bytes.data(), bytes.size());
        *piSize = static_cast<int>(bytes.size());
        return 1;
    } catch (const std::exception& e) {
        setError(piErrorCode, arErrorMessage, kInternal, e.what());
    } catch (...) {
        setError(piErrorCode, arErrorMessage, kInternal, "unknown internal error");
    }
    return 0;
}
}  // namespace

KISADLL int KISA_Enroll(int iType, unsigned char* pImage, unsigned char* pEnroll, int* piEnrollSize,
                        int* piErrorCode, char arErrorMessage[256]) {
    return extractCommon(iType, pImage, pEnroll, piEnrollSize, piErrorCode, arErrorMessage);
}

KISADLL int KISA_Attempt(int iType, unsigned char* pImage, unsigned char* pAttempt, int* piAttemptSize,
                         int* piErrorCode, char arErrorMessage[256]) {
    return extractCommon(iType, pImage, pAttempt, piAttemptSize, piErrorCode, arErrorMessage);
}

KISADLL int KISA_Compare(unsigned char* pEnroll, unsigned char* pAttempt, double* pdScore, int* piErrorCode,
                         char arErrorMessage[256]) {
    try {
        setError(piErrorCode, arErrorMessage, kOk, "OK");
        if (!pEnroll || !pAttempt || !pdScore) {
            setError(piErrorCode, arErrorMessage, kBadArgument, "null argument");
            return 0;
        }
        fp::Template a, b;
        if (!fp::deserialize(pEnroll, kMaxTemplate, a) || !fp::deserialize(pAttempt, kMaxTemplate, b)) {
            setError(piErrorCode, arErrorMessage, kBadTemplate, "invalid template");
            return 0;
        }
        // sensor profile from the enrolled template's image size (both templates normally share it)
        const fp::Params prm = fp::paramsForType(fp::defaultParams(), fp::typeForSize(a.width, a.height));
        auto pa = fp::prepare(a, prm), pb = fp::prepare(b, prm);
        double s = fp::match(*pa, *pb, prm);
        if (!std::isfinite(s)) s = 0.0;
        *pdScore = std::round(std::fmin(1.0, std::fmax(0.0, s)) * 1000.0) / 1000.0;
        return 1;
    } catch (const std::exception& e) {
        setError(piErrorCode, arErrorMessage, kInternal, e.what());
    } catch (...) {
        setError(piErrorCode, arErrorMessage, kInternal, "unknown internal error");
    }
    return 0;
}

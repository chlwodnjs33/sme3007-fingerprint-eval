// K-NBTC 지문인식 성능시험 DLL 함수 규격 ("생체인식시스템 시험·인증 안내서" 25.11, 26~29쪽).
//
// 시험 도구가 C 함수로 부르므로 함수 밖으로 C++ 예외가 나가면 안 된다.
// [예외 처리] 안에서 생긴 예외를 종류별로 잡아 오류 코드와 메시지로 바꾼다.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <exception>

#include "fp/FeatureExtractor.h"
#include "fp/Matcher.h"
#include "fp/PreparedTemplate.h"

#define KISADLL extern "C" __declspec(dllexport)

namespace {
constexpr int kMaxTemplate = 1000000;  // 규격: 템플릿은 이보다 작아야 한다

enum ErrorCode {
    kOk = 0,
    kBadArgument = 1,
    kUnknownType = 2,
    kExtractFailed = 3,
    kTemplateTooLarge = 4,
    kBadTemplate = 5,
    kInternal = 99
};

void setError(int* code, char* message, int value, const char* text) {
    if (code) *code = value;
    if (message) std::snprintf(message, 256, "%s", text);
}

// KISA_Enroll과 KISA_Attempt는 같은 템플릿을 만든다
int extractTemplate(int iType, unsigned char* image, unsigned char* out, int* size, int* code, char* message) {
    try {
        setError(code, message, kOk, "OK");
        if (!image || !out || !size) {
            setError(code, message, kBadArgument, "null argument");
            return 0;
        }
        const fp::SensorProfile* sensor = fp::SensorProfile::find(iType);
        if (!sensor) {
            setError(code, message, kUnknownType, "unsupported iType");
            return 0;
        }
        const fp::FeatureExtractor extractor(fp::ParamTable::forSensor(fp::ParamTable::defaults(), iType));
        const std::vector<uint8_t> bytes = extractor.extract(image, sensor->width, sensor->height).toBytes();
        if (bytes.size() >= static_cast<size_t>(kMaxTemplate)) {
            setError(code, message, kTemplateTooLarge, "template too large");
            return 0;
        }
        std::memcpy(out, bytes.data(), bytes.size());
        *size = static_cast<int>(bytes.size());
        return 1;
    } catch (const fp::ExtractError& e) {
        setError(code, message, kExtractFailed, e.what());  // 예: "not a usable fingerprint: only 0 minutiae found"
    } catch (const std::exception& e) {  // 메모리 부족 등
        setError(code, message, kInternal, e.what());
    } catch (...) {
        setError(code, message, kInternal, "unknown internal error");
    }
    return 0;
}
}  // namespace

KISADLL int KISA_Enroll(int iType, unsigned char* pImage, unsigned char* pEnroll, int* piEnrollSize, int* piErrorCode,
                        char arErrorMessage[256]) {
    return extractTemplate(iType, pImage, pEnroll, piEnrollSize, piErrorCode, arErrorMessage);
}

KISADLL int KISA_Attempt(int iType, unsigned char* pImage, unsigned char* pAttempt, int* piAttemptSize, int* piErrorCode,
                         char arErrorMessage[256]) {
    return extractTemplate(iType, pImage, pAttempt, piAttemptSize, piErrorCode, arErrorMessage);
}

KISADLL int KISA_Compare(unsigned char* pEnroll, unsigned char* pAttempt, double* pdScore, int* piErrorCode,
                         char arErrorMessage[256]) {
    try {
        setError(piErrorCode, arErrorMessage, kOk, "OK");
        if (!pEnroll || !pAttempt || !pdScore) {
            setError(piErrorCode, arErrorMessage, kBadArgument, "null argument");
            return 0;
        }
        const fp::FingerprintTemplate a = fp::FingerprintTemplate::fromBytes(pEnroll, kMaxTemplate);
        const fp::FingerprintTemplate b = fp::FingerprintTemplate::fromBytes(pAttempt, kMaxTemplate);
        // 센서 설정은 등록 템플릿의 영상 크기로 정한다 (두 템플릿은 보통 같은 센서)
        const fp::Params params = fp::ParamTable::forSensor(fp::ParamTable::defaults(), fp::SensorProfile::typeForSize(a.width, a.height));
        const fp::PreparedTemplate preparedA(a, params), preparedB(b, params);
        double score = fp::Matcher(params).compare(preparedA, preparedB);
        if (!std::isfinite(score)) score = 0.0;
        *pdScore = std::round(std::fmin(1.0, std::fmax(0.0, score)) * 1000.0) / 1000.0;  // 규격: 소수 셋째 자리까지
        return 1;
    } catch (const fp::TemplateFormatError&) {
        setError(piErrorCode, arErrorMessage, kBadTemplate, "invalid template");
    } catch (const std::exception& e) {
        setError(piErrorCode, arErrorMessage, kInternal, e.what());
    } catch (...) {
        setError(piErrorCode, arErrorMessage, kInternal, "unknown internal error");
    }
    return 0;
}

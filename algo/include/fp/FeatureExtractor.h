// 특징 추출: 지문 영상 → 템플릿
//
//   정규화 → 방향 추정 → 배경 분리 → 융선 간격 → Gabor 강화(2회) → 이진화 → 세선화
//   → 특징점 검출 → 거짓 특징점 제거 → 블록 방향장, 축소 융선 영상
#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "fp/FingerprintTemplate.h"
#include "fp/Params.h"

namespace fp {

// 쓸 수 없는 입력일 때 (영상 없음, 너무 작음)
class ExtractError : public std::runtime_error {
public:
    explicit ExtractError(const std::string& message) : std::runtime_error(message) {}
};

// 실험용 통계
struct ExtractStats {
    float wavelength = 0;    // 융선 간격 (px)
    int foregroundPct = 0;   // 지문 영역 비율 (%)
    int rawMinutiae = 0;     // 제거 전 특징점 수
    float clarity = 0;       // 평균 융선 선명도
};

// 눈으로 확인하기 위한 중간 영상 (8비트, 가로*세로)
struct ExtractDebug {
    std::vector<uint8_t> mask, enhanced, binary, skeleton, orientation, coherence;
    std::vector<Minutia> rawMinutiae;
};

class FeatureExtractor {
public:
    explicit FeatureExtractor(const Params& params) : m_params(params) {}

    // 영상(8비트 흑백, 가로*세로)에서 템플릿을 만든다. 쓸 수 없는 입력이면 ExtractError.
    FingerprintTemplate extract(const uint8_t* pixels, int width, int height, ExtractStats* stats = nullptr,
                                ExtractDebug* debug = nullptr) const;

private:
    Params m_params;
};

}  // namespace fp

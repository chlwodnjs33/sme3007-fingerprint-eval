// 특징점 검출과 거짓 특징점 제거.
//
// 세선화된 융선(두께 1화소)에서 이웃의 갈래 수를 센다: 1갈래 = 끝점, 3갈래 = 분기점.
// 각 갈래를 따라가(추적) 방향을 정하고, 너무 짧은 조각이나 끊긴 융선·가시·다리 같은 거짓 특징점을 지운다.
#pragma once
#include <vector>

#include "Image.h"
#include "fp/FingerprintTemplate.h"
#include "fp/Params.h"

namespace fp {

class MinutiaDetector {
public:
    MinutiaDetector(const Params& params, float wavelength) : m_params(params), m_wavelength(wavelength) {}

    // skeleton: 세선화 영상, distance: 지문 영역 경계까지 거리, coherence/quality: 방향 일관성/선명도,
    // field: 특징점 방향을 맞출 방향장
    std::vector<Minutia> detect(const ByteImage& skeleton, const FloatImage& distance, const FloatImage& coherence,
                                const FloatImage& quality, const FloatImage& field) const;
    std::vector<Minutia> removeFalse(const std::vector<Minutia>& minutiae) const;

private:
    struct Pixel {
        int x, y;
    };
    struct TraceResult {
        Pixel end;
        int steps;
    };
    // center에서 start 방향의 융선을 최대 maxSteps 화소까지 따라간다 (갈림길에서 멈춤)
    static TraceResult trace(const ByteImage& skeleton, Pixel center, Pixel start, int maxSteps);
    // 추적한 방향을 (더 매끄러운) 방향장에 맞추되, 추적 방향의 앞뒤는 유지한다
    float refineDirection(float traced, int x, int y, const FloatImage& field) const;

    const Params& m_params;
    float m_wavelength;
};

}  // namespace fp

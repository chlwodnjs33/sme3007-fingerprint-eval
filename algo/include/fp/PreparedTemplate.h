// 매칭 준비가 끝난 템플릿.
//
// 템플릿 하나를 여러 번 비교하므로, 비교할 때마다 다시 계산하지 않도록 특징점마다
// MCC 실린더(Minutia Cylinder-Code: 주변 특징점 분포를 3차원 격자에 담은 값)를 한 번만 만들어 둔다.
#pragma once
#include <cstdint>
#include <vector>

#include "fp/FingerprintTemplate.h"
#include "fp/Geometry.h"
#include "fp/Params.h"

namespace fp {

class PreparedTemplate {
public:
    PreparedTemplate(const FingerprintTemplate& t, const Params& params);

    // (x, y)가 지문 영역 블록 안인지 (방향장이 없는 템플릿이면 항상 true)
    bool isForeground(float x, float y) const;

    // ---- MCC 실린더 (유효한 실린더를 가진 특징점만)
    std::vector<Minutia> cylinderMinutiae;
    std::vector<std::vector<float>> cylinders;       // 실린더별 NS*NS*ND 값
    std::vector<std::vector<uint8_t>> cellValid;     // 실린더별 NS*NS 칸 유효 여부
    int cellsInCircle = 0;                           // 원 안에 들어가는 칸 수

    // ---- 전역 짝짓기용
    std::vector<Minutia> minutiae;  // 모든 특징점
    std::vector<Point2> hull;       // 모든 특징점의 볼록 껍질

    // ---- 블록 방향장 (FingerprintTemplate과 같음)
    int ofBlock = 0, ofW = 0, ofH = 0;
    std::vector<uint8_t> ofDir, ofQual;
    int ofValid = 0;  // 지문 영역 블록 수

    // ---- 축소 융선 영상 (FingerprintTemplate과 같음)
    int rdScale = 0, rdW = 0, rdH = 0;
    std::vector<uint8_t> ridge;
    int rdValid = 0;  // 지문 영역 화소 수

private:
    void buildCylinders(const Params& p);
};

}  // namespace fp

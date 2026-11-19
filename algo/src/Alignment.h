// 두 지문의 정렬(좌표 변환).
//
//   RigidTransform     : 회전 + 이동 (B 좌표 → A 좌표)
//   ThinPlateSpline    : 짝지은 특징점에 맞춰 휘어지는 탄성 변환 (피부가 늘어난 지문 대비)
//
// [인터페이스 + 다형성] 방향장·융선 유사도는 "A의 점을 B의 어디로 옮기는가"만 알면 계산할 수 있다.
// 그래서 AlignmentMap 인터페이스를 두고, 강체 정렬(RigidAlignmentMap)과 탄성 정렬(ElasticAlignmentMap)이
// 각자 구현한다. 같은 점수 함수를 두 정렬에 그대로 쓴다.
#pragma once
#include <vector>

#include "fp/FingerprintTemplate.h"
#include "fp/Geometry.h"

namespace fp {

// 회전 + 이동: (x, y) → (c x - s y + tx, s x + c y + ty)
struct RigidTransform {
    float c = 1, s = 0, tx = 0, ty = 0, rot = 0;

    Point2 apply(float x, float y) const { return {c * x - s * y + tx, s * x + c * y + ty}; }
    RigidTransform inverse() const;

    static RigidTransform fromPair(const Minutia& a, const Minutia& b);  // b를 a에 겹치는 변환
    // 짝지은 점들(b → a)에 가장 잘 맞는 변환 (최소제곱, 2차원 Procrustes)
    static RigidTransform fit(const std::vector<Point2>& a, const std::vector<Point2>& b);
};

// 박판 스플라인(thin-plate spline): 짝지은 점을 정확히(정규화 정도만큼) 지나는 매끄러운 변형
class ThinPlateSpline {
public:
    bool fit(const std::vector<Point2>& source, const std::vector<Point2>& target, double lambdaRelative);
    Point2 map(float x, float y) const;

private:
    static double kernel(double r2) { return r2 > 1e-12 ? r2 * std::log(r2) : 0.0; }
    std::vector<Point2> m_source;
    std::vector<double> m_wx, m_wy;  // 커널 가중치
    double m_ax[3] = {0, 1, 0}, m_ay[3] = {0, 0, 1};  // 아핀 부분
};

// A 좌표계의 점을 B 좌표계로 옮기는 정렬 (점수 계산용 인터페이스)
class AlignmentMap {
public:
    virtual ~AlignmentMap() = default;
    // A의 (x, y) → B의 점. localRotation이 있으면 그 위치에서 A→B 방향 회전량을 넣는다
    virtual Point2 toB(float x, float y, float* localRotation = nullptr) const = 0;
    // A 블록 방향(도)과 B 블록 방향(도)을 같은 좌표계로 맞춘 각도 차이 (라디안)
    virtual float blockAngleDifference(int aDegrees, int bDegrees, float localRotation) const = 0;
};

class RigidAlignmentMap final : public AlignmentMap {
public:
    explicit RigidAlignmentMap(const RigidTransform& bToA);
    Point2 toB(float x, float y, float* localRotation = nullptr) const override;
    float blockAngleDifference(int aDegrees, int bDegrees, float localRotation) const override;

private:
    RigidTransform m_aToB;
    float m_rotationDegrees;
};

// 변형을 격자 점에서 미리 계산해 두고 사이는 보간한다 (매번 스플라인을 계산하지 않도록)
class ElasticAlignmentMap final : public AlignmentMap {
public:
    // [멤버 함수 템플릿] 어떤 변환 함수(람다)든 받아 격자를 만든다
    template <class Mapping>
    ElasticAlignmentMap(int width, int height, float step, Mapping aToB);

    Point2 toB(float x, float y, float* localRotation = nullptr) const override;
    float blockAngleDifference(int aDegrees, int bDegrees, float localRotation) const override;

private:
    float m_step = 8;
    int m_gridW = 0, m_gridH = 0;
    std::vector<Point2> m_position;  // 격자 점이 옮겨진 위치
    std::vector<float> m_rotation;   // 격자 점에서의 회전량
};

template <class Mapping>
ElasticAlignmentMap::ElasticAlignmentMap(int width, int height, float step, Mapping f) : m_step(step) {
    m_gridW = static_cast<int>(std::ceil(width / step)) + 2, m_gridH = static_cast<int>(std::ceil(height / step)) + 2;
    m_position.resize(static_cast<size_t>(m_gridW) * m_gridH), m_rotation.resize(m_position.size());
    for (int j = 0; j < m_gridH; ++j)
        for (int i = 0; i < m_gridW; ++i) {
            const float x = i * step, y = j * step;
            const Point2 center = f(x, y), right = f(x + 2, y), left = f(x - 2, y);
            m_position[static_cast<size_t>(j) * m_gridW + i] = center;
            m_rotation[static_cast<size_t>(j) * m_gridW + i] = std::atan2(right.y - left.y, right.x - left.x);
        }
    // 회전량을 첫 점 기준으로 이어 붙여(unwrap) 보간해도 각이 튀지 않게 한다
    for (float& r : m_rotation) r = m_rotation[0] + angleDiff(r, m_rotation[0]);
}

}  // namespace fp

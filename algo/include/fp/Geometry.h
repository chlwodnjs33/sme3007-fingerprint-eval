// 지문 알고리즘 전체에서 쓰는 기하 도구: 점, 각도 차, 시그모이드, 볼록 껍질.
#pragma once
#include <cmath>
#include <vector>

namespace fp {

constexpr float kPi = 3.14159265358979f;

struct Point2 {
    float x = 0, y = 0;
};

// [inline 함수] 아주 자주 불리는 짧은 계산
// 두 각의 부호 있는 차이를 (-pi, pi] 로 감싼다
inline float angleDiff(float a, float b) {
    float d = std::fmod(a - b, 2 * kPi);
    if (d <= -kPi) d += 2 * kPi;
    if (d > kPi) d -= 2 * kPi;
    return d;
}

// 각을 [0, 2pi) 로 감싼다
inline float wrapTwoPi(float a) {
    a = std::fmod(a, 2 * kPi);
    return a < 0 ? a + 2 * kPi : a;
}

// 매끄러운 계단 함수: v가 mu보다 크면 1에, 작으면 0에 가까워진다 (tau가 기울기, 음수면 반대)
inline float sigmoid(float v, float mu, float tau) { return 1.f / (1.f + std::exp(-tau * (v - mu))); }

// 점들을 감싸는 가장 작은 볼록 다각형 (반시계 방향)
std::vector<Point2> convexHull(std::vector<Point2> points);
// p가 볼록 다각형 안에 있거나 tolerance 거리 안에 있으면 true
bool isNearHull(const std::vector<Point2>& hull, Point2 p, float tolerance);

}  // namespace fp

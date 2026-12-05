// 로그 눈금 좌표 변환 (DET, ROC 그래프의 FMR 축과 DET의 FNMR 축).
//
// [함수 객체: () 연산자 오버로딩] 비율 값을 로그 눈금의 화면 좌표로 바꾼다.
//   LogScale x(-4, frame.x0, frame.x1);   double px = x(0.01);
#pragma once
#include <algorithm>
#include <cmath>

namespace fpe {

class LogScale {
public:
    // minExponent: 축의 왼쪽(아래) 끝 = 10^minExponent, 오른쪽(위) 끝 = 10^0 = 1
    LogScale(int minExponent, double from, double to) : m_min(minExponent), m_from(from), m_to(to) {}

    double operator()(double value) const {
        const double l = std::log10(std::max(value, std::pow(10.0, m_min)));
        return m_from + (l - m_min) / (0 - m_min) * (m_to - m_from);
    }
    bool visible(double value) const { return value >= std::pow(10.0, m_min); }  // 0이나 축보다 작은 값은 그릴 수 없다

private:
    int m_min;
    double m_from, m_to;
};

}  // namespace fpe

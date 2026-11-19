// 값들을 모아 개수·평균·최대를 구하는 클래스 템플릿.
//
// [클래스 템플릿] 시간(ms, double)과 템플릿 크기(byte, int)처럼 자료형만 다르고 하는 일은 같은 통계를
// 한 번만 작성한다.  Accumulator<double> times;  times += 12.5;  times.mean();
// [연산자 오버로딩] += 로 값을 추가한다.
#pragma once
#include <algorithm>
#include <cstddef>

namespace fpe {

template <typename T>
class Accumulator {
public:
    Accumulator& operator+=(T value) {
        m_sum += static_cast<double>(value);
        m_max = std::max(m_max, value);
        ++m_count;
        return *this;
    }

    size_t count() const { return m_count; }
    double sum() const { return m_sum; }
    T max() const { return m_max; }  // 값이 없으면 0
    double mean() const { return m_count ? m_sum / static_cast<double>(m_count) : 0.0; }

private:
    double m_sum = 0;
    T m_max = T();
    size_t m_count = 0;
};

}  // namespace fpe

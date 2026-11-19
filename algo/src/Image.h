// 영상 클래스 템플릿: 실수 영상(Image<float>)과 바이트/이진 영상(Image<uint8_t>)을 같은 코드로 다룬다.
//
// [클래스 템플릿] 화소 자료형만 다르고 하는 일은 같으므로 한 번만 작성한다.
// [연산자 오버로딩]
//   img(x, y)  : () 연산자로 2차원 위치의 화소에 접근  (강의 09의 행렬 예제와 같은 방식)
//   img[i]     : [] 연산자로 1차원 순서(i = y * 가로 + x)의 화소에 접근 (영상 전체를 훑을 때)
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace fp {

template <typename T>
class Image {
public:
    Image() = default;
    Image(int width, int height, T fill = T{})
        : m_width(width), m_height(height), m_pixels(static_cast<size_t>(width) * height, fill) {}

    int width() const { return m_width; }
    int height() const { return m_height; }
    size_t size() const { return m_pixels.size(); }

    T& operator()(int x, int y) { return m_pixels[static_cast<size_t>(y) * m_width + x]; }
    const T& operator()(int x, int y) const { return m_pixels[static_cast<size_t>(y) * m_width + x]; }
    T& operator[](size_t i) { return m_pixels[i]; }
    const T& operator[](size_t i) const { return m_pixels[i]; }

    bool contains(int x, int y) const { return x >= 0 && y >= 0 && x < m_width && y < m_height; }
    // 영상 밖 좌표는 가장 가까운 테두리 화소로 (필터의 경계 처리)
    T clamped(int x, int y) const {
        x = x < 0 ? 0 : (x >= m_width ? m_width - 1 : x);
        y = y < 0 ? 0 : (y >= m_height ? m_height - 1 : y);
        return (*this)(x, y);
    }

    // 범위 기반 for 문 지원: for (float v : img)
    typename std::vector<T>::iterator begin() { return m_pixels.begin(); }
    typename std::vector<T>::iterator end() { return m_pixels.end(); }
    typename std::vector<T>::const_iterator begin() const { return m_pixels.begin(); }
    typename std::vector<T>::const_iterator end() const { return m_pixels.end(); }

private:
    int m_width = 0, m_height = 0;
    std::vector<T> m_pixels;  // 왼쪽 위부터 한 줄씩
};

using FloatImage = Image<float>;
using ByteImage = Image<uint8_t>;  // 이진 영상(0/1)과 마스크에도 쓴다

}  // namespace fp

// Gabor 필터 묶음: 하나의 융선 간격에 대해 방향별(기본 16개) Gabor 커널을 미리 만들어 둔다.
// 화소마다 그 위치의 융선 방향에 맞는 커널을 골라 영상과 곱해 더하면, 융선은 또렷해지고 잡음은 줄어든다.
#pragma once
#include <vector>

#include "Image.h"
#include "fp/Params.h"

namespace fp {

class GaborFilterBank {
public:
    GaborFilterBank(float wavelength, const Params& params);

    int radius() const { return m_radius; }
    int size() const { return m_size; }  // 커널 한 변 = 2 * 반지름 + 1
    int orientations() const { return static_cast<int>(m_kernels.size()); }
    const float* kernel(int orientation) const { return m_kernels[orientation].data(); }

    // 반지름 padding 만큼 테두리를 늘린 영상에서 (x, y) 의 응답 (x, y 는 늘리기 전 좌표)
    float response(const std::vector<float>& padded, int paddedWidth, int padding, int x, int y, int orientation) const;

private:
    int m_radius = 0, m_size = 0;
    std::vector<std::vector<float>> m_kernels;  // 방향별 커널 (m_size * m_size)
};

}  // namespace fp

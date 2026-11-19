#include "GaborFilterBank.h"

#include <algorithm>
#include <cmath>

#include "fp/Geometry.h"

namespace fp {

GaborFilterBank::GaborFilterBank(float L, const Params& p) {
    const int orientations = std::max(4, p.gaborBins);
    const float su = p.gaborSigmaU * L, sv = p.gaborSigmaV * L;
    m_radius = static_cast<int>(std::ceil(3.f * std::max(su, sv)));
    m_size = 2 * m_radius + 1;
    m_kernels.assign(orientations, std::vector<float>(static_cast<size_t>(m_size) * m_size));
    for (int b = 0; b < orientations; ++b) {
        const float th = b * kPi / orientations + kPi / 2;  // 융선에 수직인 방향
        const float c = std::cos(th), s = std::sin(th);
        double sum = 0;
        for (int y = -m_radius; y <= m_radius; ++y)
            for (int x = -m_radius; x <= m_radius; ++x) {
                const float u = x * c + y * s, v = -x * s + y * c;
                const float g = std::exp(-0.5f * (u * u / (su * su) + v * v / (sv * sv))) * std::cos(2 * kPi * u / L);
                m_kernels[b][(y + m_radius) * m_size + x + m_radius] = g;
                sum += g;
            }
        const float mean = static_cast<float>(sum / (m_size * m_size));  // 평균을 빼서 밝기 차이에 반응하지 않게
        for (float& g : m_kernels[b]) g -= mean;
    }
}

float GaborFilterBank::response(const std::vector<float>& pad, int pw, int padding, int x, int y, int orientation) const {
    const float* k = m_kernels[orientation].data();
    const int off = padding - m_radius;
    float acc = 0;
    for (int j = 0; j < m_size; ++j) {
        const float* row = &pad[(size_t)(y + off + j) * pw + x + off];
        const float* kr = k + j * m_size;
        for (int i = 0; i < m_size; ++i) acc += row[i] * kr[i];
    }
    return acc;
}

}  // namespace fp

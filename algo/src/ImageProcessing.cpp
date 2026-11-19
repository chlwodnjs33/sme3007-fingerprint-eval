#include "ImageProcessing.h"

#include <algorithm>
#include <cmath>

namespace fp::imaging {

void gaussianBlur(FloatImage& img, float sigma) {
    if (sigma <= 0.f) return;
    const int r = static_cast<int>(std::ceil(3.f * sigma));
    std::vector<float> k(2 * r + 1);
    float sum = 0;
    for (int i = -r; i <= r; ++i) sum += k[i + r] = std::exp(-0.5f * i * i / (sigma * sigma));
    for (float& v : k) v /= sum;

    // 분리형 필터: 가로로 한 번, 세로로 한 번
    FloatImage tmp(img.width(), img.height());
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            float acc = 0;
            for (int i = -r; i <= r; ++i) acc += k[i + r] * img.clamped(x + i, y);
            tmp(x, y) = acc;
        }
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            float acc = 0;
            for (int i = -r; i <= r; ++i) acc += k[i + r] * tmp.clamped(x, y + i);
            img(x, y) = acc;
        }
}

void boxMean(const FloatImage& src, FloatImage& dst, int r) {
    // 적분 영상(누적합)으로 창 크기와 관계없이 화소당 4번의 덧셈으로 평균을 구한다
    const int w = src.width(), h = src.height();
    std::vector<double> I(static_cast<size_t>(w + 1) * (h + 1), 0.0);
    for (int y = 0; y < h; ++y) {
        double row = 0;
        for (int x = 0; x < w; ++x) {
            row += src(x, y);
            I[(size_t)(y + 1) * (w + 1) + x + 1] = I[(size_t)y * (w + 1) + x + 1] + row;
        }
    }
    dst = FloatImage(w, h);
    for (int y = 0; y < h; ++y) {
        const int y0 = std::max(0, y - r), y1 = std::min(h - 1, y + r);
        for (int x = 0; x < w; ++x) {
            const int x0 = std::max(0, x - r), x1 = std::min(w - 1, x + r);
            const double s = I[(size_t)(y1 + 1) * (w + 1) + x1 + 1] - I[(size_t)y0 * (w + 1) + x1 + 1] -
                             I[(size_t)(y1 + 1) * (w + 1) + x0] + I[(size_t)y0 * (w + 1) + x0];
            dst(x, y) = static_cast<float>(s / ((x1 - x0 + 1) * (y1 - y0 + 1)));
        }
    }
}

void sobel(const FloatImage& s, FloatImage& gx, FloatImage& gy) {
    gx = FloatImage(s.width(), s.height());
    gy = FloatImage(s.width(), s.height());
    for (int y = 0; y < s.height(); ++y)
        for (int x = 0; x < s.width(); ++x) {
            // 3x3 이웃:  a b c / d . f / g h i
            const float a = s.clamped(x - 1, y - 1), b = s.clamped(x, y - 1), c = s.clamped(x + 1, y - 1);
            const float d = s.clamped(x - 1, y), f = s.clamped(x + 1, y);
            const float g = s.clamped(x - 1, y + 1), h = s.clamped(x, y + 1), i = s.clamped(x + 1, y + 1);
            gx(x, y) = (c + 2 * f + i) - (a + 2 * d + g);
            gy(x, y) = (g + 2 * h + i) - (a + 2 * b + c);
        }
}

float bilinear(const FloatImage& img, float x, float y) {
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - x0, fy = y - y0;
    return (1 - fy) * ((1 - fx) * img.clamped(x0, y0) + fx * img.clamped(x0 + 1, y0)) +
           fy * ((1 - fx) * img.clamped(x0, y0 + 1) + fx * img.clamped(x0 + 1, y0 + 1));
}

namespace {
void morph3(ByteImage& m, bool dilate) {
    ByteImage out(m.width(), m.height());
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x) {
            uint8_t v = dilate ? 0 : 1;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int xx = x + dx, yy = y + dy;
                    const uint8_t s = m.contains(xx, yy) ? m(xx, yy) : 0;
                    if (dilate) v |= s;
                    else v &= s;
                }
            out(x, y) = v;
        }
    m = std::move(out);
}

// 값이 value인 화소들의 8방향 연결 요소에 번호를 붙인다. 요소 수를 돌려준다.
int labelComponents(const ByteImage& m, uint8_t value, std::vector<int>& labels, std::vector<int>& sizes) {
    labels.assign(m.size(), -1);
    sizes.clear();
    std::vector<int> stack;
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x) {
            const size_t idx = (size_t)y * m.width() + x;
            if (m[idx] != value || labels[idx] >= 0) continue;
            const int id = static_cast<int>(sizes.size());
            int count = 0;
            sizes.push_back(0);
            stack.push_back(static_cast<int>(idx));
            labels[idx] = id;
            while (!stack.empty()) {  // 깊이 우선 탐색
                const int p = stack.back();
                stack.pop_back();
                ++count;
                const int px = p % m.width(), py = p / m.width();
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int xx = px + dx, yy = py + dy;
                        if (!m.contains(xx, yy)) continue;
                        const size_t q = (size_t)yy * m.width() + xx;
                        if (m[q] == value && labels[q] < 0) {
                            labels[q] = id;
                            stack.push_back(static_cast<int>(q));
                        }
                    }
            }
            sizes[id] = count;
        }
    return static_cast<int>(sizes.size());
}
}  // namespace

void dilate3(ByteImage& m) { morph3(m, true); }
void erode3(ByteImage& m) { morph3(m, false); }

void keepLargestComponent(ByteImage& m) {
    std::vector<int> labels, sizes;
    if (labelComponents(m, 1, labels, sizes) <= 1) return;
    const int largest = static_cast<int>(std::max_element(sizes.begin(), sizes.end()) - sizes.begin());
    for (size_t i = 0; i < m.size(); ++i) m[i] = (labels[i] == largest) ? 1 : 0;
}

void fillHoles(ByteImage& m) {
    // 테두리에 닿지 않는 배경 요소 = 구멍
    std::vector<int> labels, sizes;
    const int count = labelComponents(m, 0, labels, sizes);
    std::vector<char> touchesBorder(count, 0);
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x)
            if ((x == 0 || y == 0 || x == m.width() - 1 || y == m.height() - 1) && labels[(size_t)y * m.width() + x] >= 0)
                touchesBorder[labels[(size_t)y * m.width() + x]] = 1;
    for (size_t i = 0; i < m.size(); ++i)
        if (labels[i] >= 0 && !touchesBorder[labels[i]]) m[i] = 1;
}

void removeSmallComponents(ByteImage& m, uint8_t value, int minSize) {
    std::vector<int> labels, sizes;
    labelComponents(m, value, labels, sizes);
    for (size_t i = 0; i < m.size(); ++i)
        if (labels[i] >= 0 && sizes[labels[i]] < minSize) m[i] = value ? 0 : 1;
}

void zhangSuenThin(ByteImage& m) {
    const int w = m.width(), h = m.height();
    std::vector<int> toDelete;
    bool changed = true;
    auto px = [&](int x, int y) -> int { return m.contains(x, y) ? m(x, y) : 0; };
    while (changed) {
        changed = false;
        for (int pass = 0; pass < 2; ++pass) {
            toDelete.clear();
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    if (!m(x, y)) continue;
                    // 이웃 p2..p9 (위에서 시계 방향)
                    const int p2 = px(x, y - 1), p3 = px(x + 1, y - 1), p4 = px(x + 1, y), p5 = px(x + 1, y + 1);
                    const int p6 = px(x, y + 1), p7 = px(x - 1, y + 1), p8 = px(x - 1, y), p9 = px(x - 1, y - 1);
                    const int B = p2 + p3 + p4 + p5 + p6 + p7 + p8 + p9;  // 이웃 화소 수
                    if (B < 2 || B > 6) continue;
                    const int A = (!p2 && p3) + (!p3 && p4) + (!p4 && p5) + (!p5 && p6) + (!p6 && p7) + (!p7 && p8) +
                                  (!p8 && p9) + (!p9 && p2);  // 0→1 바뀌는 횟수
                    if (A != 1) continue;
                    if (pass == 0 ? ((p2 && p4 && p6) || (p4 && p6 && p8)) : ((p2 && p4 && p8) || (p2 && p6 && p8))) continue;
                    toDelete.push_back(y * w + x);
                }
            for (int i : toDelete) m[i] = 0;
            if (!toDelete.empty()) changed = true;
        }
    }
}

FloatImage chamferDistance(const ByteImage& mask) {
    const float INF = 1e9f, a = 1.f, b = 1.41421356f;  // 가로세로 1, 대각선 √2
    FloatImage d(mask.width(), mask.height());
    for (int y = 0; y < mask.height(); ++y)
        for (int x = 0; x < mask.width(); ++x) d(x, y) = mask(x, y) ? INF : 0.f;
    auto get = [&](int x, int y) { return d.contains(x, y) ? d(x, y) : 0.f; };
    // 앞에서 뒤로 한 번, 뒤에서 앞으로 한 번 훑는다
    for (int y = 0; y < mask.height(); ++y)
        for (int x = 0; x < mask.width(); ++x) {
            float& v = d(x, y);
            if (v == 0.f) continue;
            v = std::min({v, get(x - 1, y) + a, get(x, y - 1) + a, get(x - 1, y - 1) + b, get(x + 1, y - 1) + b});
        }
    for (int y = mask.height() - 1; y >= 0; --y)
        for (int x = mask.width() - 1; x >= 0; --x) {
            float& v = d(x, y);
            if (v == 0.f) continue;
            v = std::min({v, get(x + 1, y) + a, get(x, y + 1) + a, get(x + 1, y + 1) + b, get(x - 1, y + 1) + b});
        }
    return d;
}

}  // namespace fp::imaging

#include "image_ops.h"

#include <algorithm>
#include <cmath>

namespace fp {

void gaussianBlur(ImgF& img, float sigma) {
    if (sigma <= 0.f) return;
    int r = static_cast<int>(std::ceil(3.f * sigma));
    std::vector<float> k(2 * r + 1);
    float s = 0;
    for (int i = -r; i <= r; ++i) s += k[i + r] = std::exp(-0.5f * i * i / (sigma * sigma));
    for (auto& v : k) v /= s;

    ImgF tmp(img.w, img.h);
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            float acc = 0;
            for (int i = -r; i <= r; ++i) acc += k[i + r] * img.clampAt(x + i, y);
            tmp.at(x, y) = acc;
        }
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            float acc = 0;
            for (int i = -r; i <= r; ++i) acc += k[i + r] * tmp.clampAt(x, y + i);
            img.at(x, y) = acc;
        }
}

void boxMean(const ImgF& src, ImgF& dst, int r) {
    const int w = src.w, h = src.h;
    std::vector<double> I(static_cast<size_t>(w + 1) * (h + 1), 0.0);
    for (int y = 0; y < h; ++y) {
        double row = 0;
        for (int x = 0; x < w; ++x) {
            row += src.at(x, y);
            I[(size_t)(y + 1) * (w + 1) + x + 1] = I[(size_t)y * (w + 1) + x + 1] + row;
        }
    }
    dst = ImgF(w, h);
    for (int y = 0; y < h; ++y) {
        int y0 = std::max(0, y - r), y1 = std::min(h - 1, y + r);
        for (int x = 0; x < w; ++x) {
            int x0 = std::max(0, x - r), x1 = std::min(w - 1, x + r);
            double s = I[(size_t)(y1 + 1) * (w + 1) + x1 + 1] - I[(size_t)y0 * (w + 1) + x1 + 1] -
                       I[(size_t)(y1 + 1) * (w + 1) + x0] + I[(size_t)y0 * (w + 1) + x0];
            dst.at(x, y) = static_cast<float>(s / ((x1 - x0 + 1) * (y1 - y0 + 1)));
        }
    }
}

void sobel(const ImgF& s, ImgF& gx, ImgF& gy) {
    gx = ImgF(s.w, s.h);
    gy = ImgF(s.w, s.h);
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x) {
            float a = s.clampAt(x - 1, y - 1), b = s.clampAt(x, y - 1), c = s.clampAt(x + 1, y - 1);
            float d = s.clampAt(x - 1, y), f = s.clampAt(x + 1, y);
            float g = s.clampAt(x - 1, y + 1), h = s.clampAt(x, y + 1), i = s.clampAt(x + 1, y + 1);
            gx.at(x, y) = (c + 2 * f + i) - (a + 2 * d + g);
            gy.at(x, y) = (g + 2 * h + i) - (a + 2 * b + c);
        }
}

float bilinear(const ImgF& img, float x, float y) {
    int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    float fx = x - x0, fy = y - y0;
    return (1 - fy) * ((1 - fx) * img.clampAt(x0, y0) + fx * img.clampAt(x0 + 1, y0)) +
           fy * ((1 - fx) * img.clampAt(x0, y0 + 1) + fx * img.clampAt(x0 + 1, y0 + 1));
}

static void morph3(ImgU8& m, bool dilateOp) {
    ImgU8 out(m.w, m.h);
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            uint8_t v = dilateOp ? 0 : 1;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    int xx = x + dx, yy = y + dy;
                    uint8_t s = m.inside(xx, yy) ? m.at(xx, yy) : 0;
                    if (dilateOp) v |= s;
                    else v &= s;
                }
            out.at(x, y) = v;
        }
    m = std::move(out);
}
void dilate3(ImgU8& m) { morph3(m, true); }
void erode3(ImgU8& m) { morph3(m, false); }

// Labels 8-connected components of pixels == value; returns labels and sizes.
static int label(const ImgU8& m, uint8_t value, std::vector<int>& lab, std::vector<int>& sizes) {
    lab.assign(m.d.size(), -1);
    sizes.clear();
    std::vector<int> stack;
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            size_t idx = (size_t)y * m.w + x;
            if (m.d[idx] != value || lab[idx] >= 0) continue;
            int id = static_cast<int>(sizes.size()), cnt = 0;
            sizes.push_back(0);
            stack.push_back(static_cast<int>(idx));
            lab[idx] = id;
            while (!stack.empty()) {
                int p = stack.back();
                stack.pop_back();
                ++cnt;
                int px = p % m.w, py = p / m.w;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        int xx = px + dx, yy = py + dy;
                        if (!m.inside(xx, yy)) continue;
                        size_t q = (size_t)yy * m.w + xx;
                        if (m.d[q] == value && lab[q] < 0) {
                            lab[q] = id;
                            stack.push_back(static_cast<int>(q));
                        }
                    }
            }
            sizes[id] = cnt;
        }
    return static_cast<int>(sizes.size());
}

void keepLargestComponent(ImgU8& m) {
    std::vector<int> lab, sizes;
    if (label(m, 1, lab, sizes) <= 1) return;
    int best = static_cast<int>(std::max_element(sizes.begin(), sizes.end()) - sizes.begin());
    for (size_t i = 0; i < m.d.size(); ++i) m.d[i] = (lab[i] == best) ? 1 : 0;
}

void fillHoles(ImgU8& m) {
    // Background components not touching the border are holes.
    std::vector<int> lab, sizes;
    int n = label(m, 0, lab, sizes);
    std::vector<char> touches(n, 0);
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x)
            if ((x == 0 || y == 0 || x == m.w - 1 || y == m.h - 1) && lab[(size_t)y * m.w + x] >= 0)
                touches[lab[(size_t)y * m.w + x]] = 1;
    for (size_t i = 0; i < m.d.size(); ++i)
        if (lab[i] >= 0 && !touches[lab[i]]) m.d[i] = 1;
}

void removeSmallComponents(ImgU8& m, uint8_t value, int minSize) {
    std::vector<int> lab, sizes;
    label(m, value, lab, sizes);
    for (size_t i = 0; i < m.d.size(); ++i)
        if (lab[i] >= 0 && sizes[lab[i]] < minSize) m.d[i] = value ? 0 : 1;
}

void zhangSuenThin(ImgU8& m) {
    const int w = m.w, h = m.h;
    std::vector<int> del;
    bool changed = true;
    auto px = [&](int x, int y) -> int { return m.inside(x, y) ? m.at(x, y) : 0; };
    while (changed) {
        changed = false;
        for (int pass = 0; pass < 2; ++pass) {
            del.clear();
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    if (!m.at(x, y)) continue;
                    int p2 = px(x, y - 1), p3 = px(x + 1, y - 1), p4 = px(x + 1, y), p5 = px(x + 1, y + 1);
                    int p6 = px(x, y + 1), p7 = px(x - 1, y + 1), p8 = px(x - 1, y), p9 = px(x - 1, y - 1);
                    int B = p2 + p3 + p4 + p5 + p6 + p7 + p8 + p9;
                    if (B < 2 || B > 6) continue;
                    int A = (!p2 && p3) + (!p3 && p4) + (!p4 && p5) + (!p5 && p6) + (!p6 && p7) +
                            (!p7 && p8) + (!p8 && p9) + (!p9 && p2);
                    if (A != 1) continue;
                    if (pass == 0 ? (p2 * p4 * p6 || p4 * p6 * p8) : (p2 * p4 * p8 || p2 * p6 * p8)) continue;
                    del.push_back(y * w + x);
                }
            for (int i : del) m.d[i] = 0;
            if (!del.empty()) changed = true;
        }
    }
}

ImgF chamferDistance(const ImgU8& mask) {
    const float INF = 1e9f, a = 1.f, b = 1.41421356f;
    ImgF d(mask.w, mask.h);
    for (int y = 0; y < mask.h; ++y)
        for (int x = 0; x < mask.w; ++x) d.at(x, y) = mask.at(x, y) ? INF : 0.f;
    auto get = [&](int x, int y) { return d.inside(x, y) ? d.at(x, y) : 0.f; };
    for (int y = 0; y < mask.h; ++y)
        for (int x = 0; x < mask.w; ++x) {
            float& v = d.at(x, y);
            if (v == 0.f) continue;
            v = std::min({v, get(x - 1, y) + a, get(x, y - 1) + a, get(x - 1, y - 1) + b, get(x + 1, y - 1) + b});
        }
    for (int y = mask.h - 1; y >= 0; --y)
        for (int x = mask.w - 1; x >= 0; --x) {
            float& v = d.at(x, y);
            if (v == 0.f) continue;
            v = std::min({v, get(x + 1, y) + a, get(x, y + 1) + a, get(x + 1, y + 1) + b, get(x - 1, y + 1) + b});
        }
    return d;
}

}  // namespace fp

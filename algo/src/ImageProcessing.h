// Small image-processing toolkit (float images, separable filters, morphology).
#pragma once
#include <cstdint>
#include <vector>

namespace fp {

template <typename T>
struct Grid {
    int w = 0, h = 0;
    std::vector<T> d;
    Grid() = default;
    Grid(int w_, int h_, T v = T{}) : w(w_), h(h_), d(static_cast<size_t>(w_) * h_, v) {}
    T& at(int x, int y) { return d[static_cast<size_t>(y) * w + x]; }
    const T& at(int x, int y) const { return d[static_cast<size_t>(y) * w + x]; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    T clampAt(int x, int y) const {
        x = x < 0 ? 0 : (x >= w ? w - 1 : x);
        y = y < 0 ? 0 : (y >= h ? h - 1 : y);
        return at(x, y);
    }
};
using ImgF = Grid<float>;
using ImgU8 = Grid<uint8_t>;

void gaussianBlur(ImgF& img, float sigma);
void boxMean(const ImgF& src, ImgF& dst, int radius);          // clamped borders
void sobel(const ImgF& src, ImgF& gx, ImgF& gy);
float bilinear(const ImgF& img, float x, float y);

// Binary helpers (0/1 grids)
void dilate3(ImgU8& m);
void erode3(ImgU8& m);
void keepLargestComponent(ImgU8& m);
void fillHoles(ImgU8& m);
void removeSmallComponents(ImgU8& m, uint8_t value, int minSize);  // 8-connected
void zhangSuenThin(ImgU8& m);
ImgF chamferDistance(const ImgU8& mask);  // distance to nearest 0 (image border counts as 0)

}  // namespace fp

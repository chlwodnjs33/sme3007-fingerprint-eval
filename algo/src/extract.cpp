// Feature extraction: segmentation -> normalization -> orientation -> wavelength
// -> Gabor enhancement -> binarization -> thinning -> minutiae -> filtering.
#include <algorithm>
#include <cmath>
#include <numeric>

#include "fp/fpalgo.h"
#include "image_ops.h"

namespace fp {
namespace {

constexpr float kPi = 3.14159265358979f;

float angDiff(float a, float b) {  // signed difference wrapped to (-pi, pi]
    float d = std::fmod(a - b, 2 * kPi);
    if (d <= -kPi) d += 2 * kPi;
    if (d > kPi) d -= 2 * kPi;
    return d;
}
float wrap2pi(float a) {
    a = std::fmod(a, 2 * kPi);
    return a < 0 ? a + 2 * kPi : a;
}

// ---------------------------------------------------------------- segmentation
// coh: pixel-wise orientation coherence (ridge-like structure => high)
ImgU8 segment(const ImgF& img, const ImgF& coh, const Params& p) {
    const int B = std::max(4, p.segBlock);
    const int bw = (img.w + B - 1) / B, bh = (img.h + B - 1) / B;
    ImgF bstd(bw, bh), bcoh(bw, bh);
    std::vector<float> all;
    for (int by = 0; by < bh; ++by)
        for (int bx = 0; bx < bw; ++bx) {
            double s = 0, s2 = 0, c = 0;
            int n = 0;
            for (int y = by * B; y < std::min(img.h, (by + 1) * B); ++y)
                for (int x = bx * B; x < std::min(img.w, (bx + 1) * B); ++x) {
                    float v = img.at(x, y);
                    s += v, s2 += v * v, c += coh.at(x, y), ++n;
                }
            double m = s / n;
            float sd = static_cast<float>(std::sqrt(std::max(0.0, s2 / n - m * m)));
            bstd.at(bx, by) = sd;
            bcoh.at(bx, by) = static_cast<float>(c / n);
            all.push_back(sd);
        }
    std::sort(all.begin(), all.end());
    float p90 = all[static_cast<size_t>(0.9 * (all.size() - 1))];
    float thr = p.segStdRatio * p90;

    ImgU8 bm(bw, bh);
    for (size_t i = 0; i < bm.d.size(); ++i) bm.d[i] = bstd.d[i] > thr && bcoh.d[i] >= p.segCohMin;
    dilate3(bm), erode3(bm);  // close
    erode3(bm), dilate3(bm);  // open
    keepLargestComponent(bm);
    fillHoles(bm);

    ImgF bf(bw, bh);
    for (size_t i = 0; i < bm.d.size(); ++i) bf.d[i] = bm.d[i];
    ImgU8 mask(img.w, img.h);
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x)
            mask.at(x, y) = bilinear(bf, (x + 0.5f) / B - 0.5f, (y + 0.5f) / B - 0.5f) >= 0.5f;
    return mask;
}

// ---------------------------------------------------------------- normalization
ImgF normalize(const ImgF& img, int r) {
    ImgF mean, msq, sq(img.w, img.h);
    for (size_t i = 0; i < img.d.size(); ++i) sq.d[i] = img.d[i] * img.d[i];
    boxMean(img, mean, r);
    boxMean(sq, msq, r);
    ImgF n(img.w, img.h);
    for (size_t i = 0; i < img.d.size(); ++i) {
        float sd = std::sqrt(std::max(0.f, msq.d[i] - mean.d[i] * mean.d[i]));
        n.d[i] = std::clamp((img.d[i] - mean.d[i]) / (sd + 4.f), -3.f, 3.f);
    }
    return n;
}

// ---------------------------------------------------------------- orientation
void orientation(const ImgF& n, float sigma, ImgF& theta, ImgF& coh) {
    ImgF g = n;
    gaussianBlur(g, 1.0f);
    ImgF gx, gy;
    sobel(g, gx, gy);
    ImgF gxx(n.w, n.h), gyy(n.w, n.h), gxy(n.w, n.h);
    for (size_t i = 0; i < n.d.size(); ++i) {
        gxx.d[i] = gx.d[i] * gx.d[i];
        gyy.d[i] = gy.d[i] * gy.d[i];
        gxy.d[i] = gx.d[i] * gy.d[i];
    }
    gaussianBlur(gxx, sigma);
    gaussianBlur(gyy, sigma);
    gaussianBlur(gxy, sigma);
    theta = ImgF(n.w, n.h);
    coh = ImgF(n.w, n.h);
    for (size_t i = 0; i < n.d.size(); ++i) {
        float a = gxx.d[i] - gyy.d[i], b = 2 * gxy.d[i];
        float t = 0.5f * std::atan2(b, a) + kPi / 2;  // ridge direction = gradient + 90deg
        if (t >= kPi) t -= kPi;
        theta.d[i] = t;
        coh.d[i] = std::sqrt(a * a + b * b) / (gxx.d[i] + gyy.d[i] + 1e-6f);
    }
}

// ---------------------------------------------------------------- ridge wavelength
float estimateWavelength(const ImgF& n, const ImgU8& mask, const ImgF& theta, const ImgF& coh, int B) {
    std::vector<float> lams;
    const int L = 2 * B, W = B;
    std::vector<float> s(L), t(L);
    for (int cy = B / 2; cy < n.h; cy += B)
        for (int cx = B / 2; cx < n.w; cx += B) {
            if (!mask.at(cx, cy) || coh.at(cx, cy) < 0.4f) continue;
            float th = theta.at(cx, cy);
            float dx = std::cos(th), dy = std::sin(th), nx = -dy, ny = dx;
            for (int k = 0; k < L; ++k) {
                float acc = 0;
                for (int m = -W / 2; m < W / 2; ++m)
                    acc += bilinear(n, cx + (k - L / 2) * nx + m * dx, cy + (k - L / 2) * ny + m * dy);
                t[k] = acc / W;
            }
            for (int k = 0; k < L; ++k) s[k] = 0.25f * t[std::max(0, k - 1)] + 0.5f * t[k] + 0.25f * t[std::min(L - 1, k + 1)];
            int first = -1, last = -1, cnt = 0;
            for (int k = 1; k < L - 1; ++k)
                if (s[k] > s[k - 1] && s[k] >= s[k + 1]) {
                    if (first < 0) first = k;
                    last = k;
                    ++cnt;
                }
            if (cnt >= 2) {
                float lam = float(last - first) / (cnt - 1);
                if (lam >= 4 && lam <= 20) lams.push_back(lam);
            }
        }
    if (lams.size() < 3) return 9.f;
    std::nth_element(lams.begin(), lams.begin() + lams.size() / 2, lams.end());
    return std::clamp(lams[lams.size() / 2], 5.f, 16.f);
}

// ---------------------------------------------------------------- gabor
ImgF gaborEnhance(const ImgF& n, const ImgU8& mask, const ImgF& theta, float lam, const Params& p) {
    const int NB = std::max(4, p.gaborBins);
    const float su = p.gaborSigmaU * lam, sv = p.gaborSigmaV * lam;
    const int r = static_cast<int>(std::ceil(3.f * std::max(su, sv)));
    const int K = 2 * r + 1;
    std::vector<std::vector<float>> kern(NB, std::vector<float>(K * K));
    for (int b = 0; b < NB; ++b) {
        float th = b * kPi / NB + kPi / 2;  // normal to ridges
        float c = std::cos(th), s = std::sin(th);
        double sum = 0;
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x) {
                float u = x * c + y * s, v = -x * s + y * c;
                float g = std::exp(-0.5f * (u * u / (su * su) + v * v / (sv * sv))) * std::cos(2 * kPi * u / lam);
                kern[b][(y + r) * K + x + r] = g;
                sum += g;
            }
        float mean = static_cast<float>(sum / (K * K));
        for (auto& g : kern[b]) g -= mean;
    }
    // padded copy for branch-free inner loop
    const int pw = n.w + 2 * r;
    std::vector<float> pad(static_cast<size_t>(pw) * (n.h + 2 * r));
    for (int y = 0; y < n.h + 2 * r; ++y)
        for (int x = 0; x < pw; ++x) pad[(size_t)y * pw + x] = n.clampAt(x - r, y - r);

    ImgF e(n.w, n.h, 0.f);
    for (int y = 0; y < n.h; ++y)
        for (int x = 0; x < n.w; ++x) {
            if (!mask.at(x, y)) continue;
            int b = static_cast<int>(std::lround(theta.at(x, y) / kPi * NB)) % NB;
            const float* k = kern[b].data();
            float acc = 0;
            for (int j = 0; j < K; ++j) {
                const float* row = &pad[(size_t)(y + j) * pw + x];
                const float* kr = k + j * K;
                for (int i = 0; i < K; ++i) acc += row[i] * kr[i];
            }
            e.at(x, y) = acc;
        }
    return e;
}

// ---------------------------------------------------------------- minutiae
// Circular 8-neighbourhood, clockwise from east. Even indices are 4-neighbours.
const int kDX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
const int kDY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

struct Pt { int x, y; };

struct TraceResult { Pt end; int steps; };

TraceResult trace(const ImgU8& sk, Pt center, Pt start, int maxSteps) {
    std::vector<Pt> visited{center};
    for (int i = 0; i < 8; ++i) {
        Pt q{center.x + kDX[i], center.y + kDY[i]};
        if (!(q.x == start.x && q.y == start.y)) visited.push_back(q);
    }
    auto isVisited = [&](int x, int y) {
        for (const auto& v : visited)
            if (v.x == x && v.y == y) return true;
        return false;
    };
    Pt cur = start;
    int steps = 1;
    while (steps < maxSteps) {
        Pt cand[8];
        int nc = 0;
        for (int i = 0; i < 8; ++i) {
            int x = cur.x + kDX[i], y = cur.y + kDY[i];
            if (sk.inside(x, y) && sk.at(x, y) && !isVisited(x, y)) cand[nc++] = {x, y};
        }
        if (nc == 0) break;
        Pt next = cand[0];
        if (nc == 2) {
            bool adjacent = std::abs(cand[0].x - cand[1].x) <= 1 && std::abs(cand[0].y - cand[1].y) <= 1;
            if (!adjacent) break;  // junction
            bool c0four = cand[0].x == cur.x || cand[0].y == cur.y;
            next = c0four ? cand[0] : cand[1];
        } else if (nc > 2) {
            break;  // junction
        }
        visited.push_back(cur);
        for (int i = 0; i < nc; ++i) visited.push_back(cand[i]);
        cur = next;
        ++steps;
    }
    return {cur, steps};
}

std::vector<Minutia> detectMinutiae(const ImgU8& sk, const ImgF& dist, const ImgF& coh, const ImgF& field,
                                    float lam, const Params& p) {
    std::vector<Minutia> out;
    // Snap a traced direction to the (smoother) orientation field, keeping the trace's sense.
    auto refine = [&](float traced, int x, int y) {
        if (!p.dirFromField) return wrap2pi(traced);
        float f = field.at(x, y);
        return wrap2pi(std::fabs(angDiff(f, traced)) <= kPi / 2 ? f : f + kPi);
    };
    const float margin = p.borderMargin * lam;
    const int L = std::max(3, static_cast<int>(std::lround(p.traceLen * lam)));
    for (int y = 1; y < sk.h - 1; ++y)
        for (int x = 1; x < sk.w - 1; ++x) {
            if (!sk.at(x, y) || dist.at(x, y) < margin || coh.at(x, y) < p.minCoherence) continue;
            int v[8];
            for (int i = 0; i < 8; ++i) v[i] = sk.at(x + kDX[i], y + kDY[i]);
            // runs of 1s in circular order -> branches
            int runs = 0;
            Pt starts[8];
            for (int i = 0; i < 8; ++i)
                if (v[i] && !v[(i + 7) % 8]) {
                    // pick a 4-neighbour inside this run if possible
                    int pick = i;
                    for (int j = i; v[j % 8] && j < i + 8; ++j)
                        if ((j % 8) % 2 == 0) { pick = j % 8; break; }
                    starts[runs++] = {x + kDX[pick], y + kDY[pick]};
                }
            Pt c{x, y};
            if (runs == 1) {
                TraceResult t = trace(sk, c, starts[0], L);
                if (t.steps < 0.6f * L) continue;  // isolated short fragment
                Minutia m;
                m.x = float(x), m.y = float(y);
                m.theta = refine(std::atan2(float(t.end.y - y), float(t.end.x - x)), x, y);  // into ridge body
                m.type = kEnding;
                m.quality = static_cast<uint8_t>(std::clamp(coh.at(x, y), 0.f, 1.f) * 100);
                out.push_back(m);
            } else if (runs == 3) {
                float a[3];
                bool ok = true;
                for (int b = 0; b < 3; ++b) {
                    TraceResult t = trace(sk, c, starts[b], L);
                    if (t.steps < 0.5f * L) { ok = false; break; }
                    a[b] = std::atan2(float(t.end.y - y), float(t.end.x - x));
                }
                if (!ok) continue;
                int bi = 0, bj = 1;
                float best = 1e9f;
                for (int i = 0; i < 3; ++i)
                    for (int j = i + 1; j < 3; ++j) {
                        float d = std::fabs(angDiff(a[i], a[j]));
                        if (d < best) best = d, bi = i, bj = j;
                    }
                Minutia m;
                m.x = float(x), m.y = float(y);
                m.theta = refine(std::atan2(std::sin(a[bi]) + std::sin(a[bj]), std::cos(a[bi]) + std::cos(a[bj])), x, y);
                m.type = kBifurcation;
                m.quality = static_cast<uint8_t>(std::clamp(coh.at(x, y), 0.f, 1.f) * 100);
                out.push_back(m);
            }
        }
    return out;
}

std::vector<Minutia> filterMinutiae(const std::vector<Minutia>& in, float lam, const Params& p) {
    const float D = p.filterDist * lam, D2 = D * D;
    std::vector<char> drop(in.size(), 0);
    for (size_t i = 0; i < in.size(); ++i)
        for (size_t j = i + 1; j < in.size(); ++j) {
            float dx = in[i].x - in[j].x, dy = in[i].y - in[j].y;
            if (dx * dx + dy * dy >= D2) continue;
            bool bothEnd = in[i].type == kEnding && in[j].type == kEnding;
            if (bothEnd) {
                // broken ridge: two endings facing each other
                if (std::fabs(angDiff(in[i].theta, in[j].theta)) > 2.3f) drop[i] = drop[j] = 1;
            } else {
                drop[i] = drop[j] = 1;  // spur (ending+bif) or bridge/hole (bif+bif)
            }
        }
    std::vector<Minutia> out;
    for (size_t i = 0; i < in.size(); ++i)
        if (!drop[i]) out.push_back(in[i]);
    if (static_cast<int>(out.size()) > p.maxMinutiae) {
        std::stable_sort(out.begin(), out.end(), [](const Minutia& a, const Minutia& b) { return a.quality > b.quality; });
        out.resize(p.maxMinutiae);
    }
    return out;
}

}  // namespace

bool extract(const uint8_t* pixels, int width, int height, const Params& p, Template& out,
             ExtractStats* stats, ExtractDebug* dbg) {
    out = Template{};
    if (!pixels || width < 32 || height < 32) return false;
    out.width = width;
    out.height = height;

    ImgF img(width, height);
    for (size_t i = 0; i < img.d.size(); ++i) img.d[i] = pixels[i];

    ImgF n = normalize(img, p.normRadius);
    ImgF theta, coh;
    orientation(n, p.oriSigma, theta, coh);
    ImgU8 mask = segment(img, coh, p);
    float lam = estimateWavelength(n, mask, theta, coh, p.segBlock);
    ImgF e = gaborEnhance(n, mask, theta, lam, p);

    ImgU8 ridge(width, height);
    for (size_t i = 0; i < ridge.d.size(); ++i) ridge.d[i] = mask.d[i] && e.d[i] < 0.f;
    int minArea = static_cast<int>(lam * lam * 0.5f);
    removeSmallComponents(ridge, 1, minArea);  // specks
    removeSmallComponents(ridge, 0, minArea);  // pores / small holes in ridges
    for (size_t i = 0; i < ridge.d.size(); ++i) ridge.d[i] &= mask.d[i];
    ImgU8 binary = ridge;
    zhangSuenThin(ridge);

    ImgF dist = chamferDistance(mask);
    std::vector<Minutia> raw = detectMinutiae(ridge, dist, coh, theta, lam, p);
    out.minutiae = filterMinutiae(raw, lam, p);

    if (dbg) {
        const size_t N = img.d.size();
        dbg->mask.resize(N), dbg->enhanced.resize(N), dbg->binary.resize(N), dbg->skeleton.resize(N);
        dbg->orientation.resize(N), dbg->coherence.resize(N);
        float emax = 1e-6f;
        for (float v : e.d) emax = std::max(emax, std::fabs(v));
        for (size_t i = 0; i < N; ++i) {
            dbg->mask[i] = mask.d[i] ? 255 : 0;
            dbg->enhanced[i] = static_cast<uint8_t>(std::clamp(128.f + 127.f * e.d[i] / emax, 0.f, 255.f));
            dbg->binary[i] = binary.d[i] ? 255 : 0;
            dbg->skeleton[i] = ridge.d[i] ? 255 : 0;
            dbg->orientation[i] = static_cast<uint8_t>(theta.d[i] / kPi * 255.f);
            dbg->coherence[i] = static_cast<uint8_t>(std::clamp(coh.d[i], 0.f, 1.f) * 255.f);
        }
        dbg->rawMinutiae = raw;
    }

    if (stats) {
        stats->wavelength = lam;
        stats->foregroundPct = static_cast<int>(100.0 * std::accumulate(mask.d.begin(), mask.d.end(), 0) / mask.d.size());
        stats->rawMinutiae = static_cast<int>(raw.size());
    }
    return true;
}

}  // namespace fp

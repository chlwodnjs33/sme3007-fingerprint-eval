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
float estimateWavelength(const ImgF& n, const ImgU8& mask, const ImgF& theta, const ImgF& coh, int B,
                         ImgF* blockLam = nullptr) {
    std::vector<float> lams;
    if (blockLam) *blockLam = ImgF((n.w + B - 1) / B, (n.h + B - 1) / B, 0.f);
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
                if (lam >= 4 && lam <= 20) {
                    lams.push_back(lam);
                    if (blockLam) blockLam->at(cx / B, cy / B) = lam;
                }
            }
        }
    if (lams.size() < 3) return 9.f;
    std::nth_element(lams.begin(), lams.begin() + lams.size() / 2, lams.end());
    return std::clamp(lams[lams.size() / 2], 5.f, 16.f);
}

// Per-pixel wavelength from sparse block estimates: fill gaps, smooth, upsample.
ImgF wavelengthMap(ImgF blk, float global, int B, int w, int h) {
    ImgF val(blk.w, blk.h), wt(blk.w, blk.h);
    for (size_t i = 0; i < blk.d.size(); ++i) {
        bool has = blk.d[i] > 0;
        val.d[i] = has ? std::clamp(blk.d[i], 0.7f * global, 1.4f * global) : 0.f;
        wt.d[i] = has;
    }
    gaussianBlur(val, 1.5f);
    gaussianBlur(wt, 1.5f);
    for (size_t i = 0; i < blk.d.size(); ++i) {
        float a = std::min(1.f, wt.d[i] * 2.f);  // fall back to the global value where estimates are sparse
        blk.d[i] = wt.d[i] > 1e-3f ? a * (val.d[i] / wt.d[i]) + (1 - a) * global : global;
    }
    ImgF out(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) out.at(x, y) = bilinear(blk, (x + 0.5f) / B - 0.5f, (y + 0.5f) / B - 0.5f);
    return out;
}

// Second-pass orientation smoothing: blend the local orientation with a heavily smoothed field,
// trusting the local estimate in proportion to its coherence.
void smoothOrientation(ImgF& theta, const ImgF& coh, float sigma) {
    ImgF sx(theta.w, theta.h), sy(theta.w, theta.h);
    for (size_t i = 0; i < theta.d.size(); ++i) {
        sx.d[i] = coh.d[i] * std::cos(2 * theta.d[i]);
        sy.d[i] = coh.d[i] * std::sin(2 * theta.d[i]);
    }
    gaussianBlur(sx, sigma);
    gaussianBlur(sy, sigma);
    for (size_t i = 0; i < theta.d.size(); ++i) {
        float c = std::clamp(coh.d[i], 0.f, 1.f);
        float ln = std::hypot(sx.d[i], sy.d[i]) + 1e-6f;
        float ax = c * std::cos(2 * theta.d[i]) + (1 - c) * sx.d[i] / ln;
        float ay = c * std::sin(2 * theta.d[i]) + (1 - c) * sy.d[i] / ln;
        float t = 0.5f * std::atan2(ay, ax);
        if (t < 0) t += kPi;
        if (t >= kPi) t -= kPi;
        theta.d[i] = t;
    }
}

// Local ridge clarity: normalized correlation between the normalized image and its Gabor response
// over a window of radius r. Clear ridge-valley structure -> close to 1; noise/smudge -> near 0.
ImgF clarityMap(const ImgF& n, const ImgF& e, const ImgU8& mask, int r) {
    ImgF ne(n.w, n.h), nn(n.w, n.h), ee(n.w, n.h);
    for (size_t i = 0; i < n.d.size(); ++i) {
        float a = mask.d[i] ? n.d[i] : 0.f, b = mask.d[i] ? e.d[i] : 0.f;
        ne.d[i] = a * b, nn.d[i] = a * a, ee.d[i] = b * b;
    }
    ImgF mne, mnn, mee;
    boxMean(ne, mne, r);
    boxMean(nn, mnn, r);
    boxMean(ee, mee, r);
    ImgF q(n.w, n.h, 0.f);
    for (size_t i = 0; i < n.d.size(); ++i)
        q.d[i] = std::max(0.f, mne.d[i]) / (std::sqrt(mnn.d[i] * mee.d[i]) + 1e-6f);
    return q;
}

// ---------------------------------------------------------------- gabor
// Oriented Gabor filtering. With lamMap, a kernel bank per 0.5 px wavelength bin is used.
ImgF gaborEnhance(const ImgF& n, const ImgU8& mask, const ImgF& theta, float lam, const Params& p,
                  const ImgF* lamMap = nullptr) {
    const int NB = std::max(4, p.gaborBins);
    struct Bank { int r = 0, K = 0; std::vector<std::vector<float>> k; };
    auto makeBank = [&](float L) {
        Bank bk;
        const float su = p.gaborSigmaU * L, sv = p.gaborSigmaV * L;
        bk.r = static_cast<int>(std::ceil(3.f * std::max(su, sv)));
        bk.K = 2 * bk.r + 1;
        bk.k.assign(NB, std::vector<float>(static_cast<size_t>(bk.K) * bk.K));
        for (int b = 0; b < NB; ++b) {
            float th = b * kPi / NB + kPi / 2;  // normal to ridges
            float c = std::cos(th), s = std::sin(th);
            double sum = 0;
            for (int y = -bk.r; y <= bk.r; ++y)
                for (int x = -bk.r; x <= bk.r; ++x) {
                    float u = x * c + y * s, v = -x * s + y * c;
                    float g = std::exp(-0.5f * (u * u / (su * su) + v * v / (sv * sv))) * std::cos(2 * kPi * u / L);
                    bk.k[b][(y + bk.r) * bk.K + x + bk.r] = g;
                    sum += g;
                }
            float mean = static_cast<float>(sum / (bk.K * bk.K));
            for (auto& g : bk.k[b]) g -= mean;
        }
        return bk;
    };
    const float step = 0.5f;
    std::vector<Bank> banks;
    float lamMin = lam, lamMax = lam;
    if (lamMap) {
        for (float v : lamMap->d) lamMin = std::min(lamMin, v), lamMax = std::max(lamMax, v);
        for (float L = lamMin; L <= lamMax + 0.5f * step; L += step) banks.push_back(makeBank(L));
    } else {
        banks.push_back(makeBank(lam));
    }
    int r = 0;
    for (const auto& b : banks) r = std::max(r, b.r);
    // padded copy for branch-free inner loop
    const int pw = n.w + 2 * r;
    std::vector<float> pad(static_cast<size_t>(pw) * (n.h + 2 * r));
    for (int y = 0; y < n.h + 2 * r; ++y)
        for (int x = 0; x < pw; ++x) pad[(size_t)y * pw + x] = n.clampAt(x - r, y - r);

    const int nBanks = static_cast<int>(banks.size());
    ImgF e(n.w, n.h, 0.f);
    for (int y = 0; y < n.h; ++y)
        for (int x = 0; x < n.w; ++x) {
            if (!mask.at(x, y)) continue;
            int bi = lamMap ? std::clamp(static_cast<int>(std::lround((lamMap->at(x, y) - lamMin) / step)), 0, nBanks - 1) : 0;
            const Bank& bk = banks[bi];
            int b = static_cast<int>(std::lround(theta.at(x, y) / kPi * NB)) % NB;
            const float* k = bk.k[b].data();
            const int off = r - bk.r;
            float acc = 0;
            for (int j = 0; j < bk.K; ++j) {
                const float* row = &pad[(size_t)(y + off + j) * pw + x + off];
                const float* kr = k + j * bk.K;
                for (int i = 0; i < bk.K; ++i) acc += row[i] * kr[i];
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

std::vector<Minutia> detectMinutiae(const ImgU8& sk, const ImgF& dist, const ImgF& coh, const ImgF& qual, const ImgF& field,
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
            if (!sk.at(x, y) || dist.at(x, y) < margin || coh.at(x, y) < p.minCoherence ||
                qual.at(x, y) < p.qualMin) continue;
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
                m.quality = static_cast<uint8_t>(std::clamp(qual.at(x, y), 0.f, 1.f) * 100);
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
                m.quality = static_cast<uint8_t>(std::clamp(qual.at(x, y), 0.f, 1.f) * 100);
                out.push_back(m);
            }
        }
    return out;
}

std::vector<Minutia> filterMinutiae(const std::vector<Minutia>& in, float lam, const Params& p) {
    const float D = p.filterDist * lam, D2 = D * D;
    const float G = p.filterGap * lam, G2 = G * G;
    std::vector<char> drop(in.size(), 0);
    for (size_t i = 0; i < in.size(); ++i)
        for (size_t j = i + 1; j < in.size(); ++j) {
            float dx = in[i].x - in[j].x, dy = in[i].y - in[j].y;
            bool bothEnd = in[i].type == kEnding && in[j].type == kEnding;
            float d2 = dx * dx + dy * dy;
            if (bothEnd && d2 >= D2 && d2 < G2) {
                // longer ridge gap (dry/dotted ridges): endings facing each other along the line joining them.
                // Ending direction points into its ridge body, so i's outward direction (theta+pi) points at j.
                float a = std::atan2(in[j].y - in[i].y, in[j].x - in[i].x);
                if (std::fabs(angDiff(in[i].theta + kPi, a)) < 0.5f && std::fabs(angDiff(in[j].theta, a)) < 0.5f)
                    drop[i] = drop[j] = 1;
                continue;
            }
            if (d2 >= D2) continue;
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
    if (p.oriSigma2 > 0) smoothOrientation(theta, coh, p.oriSigma2);
    const ImgF theta0 = theta;  // smooth first-pass field (orientation-field template)
    ImgF blockLam;
    float lam = estimateWavelength(n, mask, theta, coh, p.segBlock, &blockLam);
    ImgF lamMap;
    if (p.localFreq) lamMap = wavelengthMap(blockLam, lam, p.segBlock, width, height);
    const ImgF* lm = p.localFreq ? &lamMap : nullptr;
    ImgF e = gaborEnhance(n, mask, theta, lam, p, lm);
    for (int pass = 1; pass < p.enhPasses; ++pass) {
        // Re-estimate orientation on the enhanced image (cleaner gradients), then filter the original again.
        ImgF en = normalize(e, p.normRadius);
        ImgF th2, coh2;
        orientation(en, p.oriSigmaPass2, th2, coh2);
        if (p.oriSigma2 > 0) smoothOrientation(th2, coh2, p.oriSigma2);
        theta = th2;
        e = gaborEnhance(n, mask, theta, lam, p, lm);
    }

    ImgU8 ridge(width, height);
    for (size_t i = 0; i < ridge.d.size(); ++i) ridge.d[i] = mask.d[i] && e.d[i] < 0.f;
    int minArea = static_cast<int>(lam * lam * 0.5f);
    removeSmallComponents(ridge, 1, minArea);  // specks
    removeSmallComponents(ridge, 0, minArea);  // pores / small holes in ridges
    for (size_t i = 0; i < ridge.d.size(); ++i) ridge.d[i] &= mask.d[i];
    ImgU8 binary = ridge;
    zhangSuenThin(ridge);

    ImgF dist = chamferDistance(mask);
    ImgF qual = clarityMap(n, e, mask, std::max(2, static_cast<int>(std::lround(p.qualRadius * lam))));
    std::vector<Minutia> raw = detectMinutiae(ridge, dist, coh, qual, p.minuDirField == 1 ? theta0 : theta, lam, p);
    out.minutiae = filterMinutiae(raw, lam, p);

    // Block orientation field (doubled-angle mean weighted by clarity) for orientation-field matching.
    {
        const int B = std::clamp(p.ofBlock, 4, 64);
        const ImgF& of = p.ofSource == 1 ? theta0 : theta;
        out.ofBlock = B;
        out.ofW = (width + B - 1) / B;
        out.ofH = (height + B - 1) / B;
        out.ofDir.assign(static_cast<size_t>(out.ofW) * out.ofH, 255);
        out.ofQual.assign(out.ofDir.size(), 0);
        for (int by = 0; by < out.ofH; ++by)
            for (int bx = 0; bx < out.ofW; ++bx) {
                double sx = 0, sy = 0, q = 0;
                int inMask = 0, cnt = 0;
                for (int y = by * B; y < std::min(height, (by + 1) * B); ++y)
                    for (int x = bx * B; x < std::min(width, (bx + 1) * B); ++x) {
                        ++cnt;
                        if (!mask.at(x, y)) continue;
                        ++inMask;
                        float w = qual.at(x, y) + 0.05f;
                        sx += w * std::cos(2 * of.at(x, y)), sy += w * std::sin(2 * of.at(x, y));
                        q += qual.at(x, y);
                    }
                if (inMask * 2 < cnt) continue;
                float t = 0.5f * static_cast<float>(std::atan2(sy, sx));
                if (t < 0) t += kPi;
                const size_t k = static_cast<size_t>(by) * out.ofW + bx;
                out.ofDir[k] = static_cast<uint8_t>(std::lround(t / kPi * 180.f) % 180);
                out.ofQual[k] = static_cast<uint8_t>(std::clamp(q / inMask, 0.0, 1.0) * 255);
            }
    }

    // Downsampled enhanced ridge image for ridge-pattern correlation matching.
    if (p.rdScale > 0) {
        const int S = std::clamp(p.rdScale, 1, 8);
        out.rdScale = S;
        out.rdW = width / S;
        out.rdH = height / S;
        double ss = 0;
        long cnt = 0;
        for (size_t i = 0; i < e.d.size(); ++i)
            if (mask.d[i]) ss += double(e.d[i]) * e.d[i], ++cnt;
        const float rms = static_cast<float>(std::sqrt(ss / std::max(1L, cnt))) + 1e-6f;
        out.ridge.assign(static_cast<size_t>(out.rdW) * out.rdH, 0);
        for (int v = 0; v < out.rdH; ++v)
            for (int u = 0; u < out.rdW; ++u) {
                float acc = 0;
                int inMask = 0;
                for (int y = v * S; y < (v + 1) * S; ++y)
                    for (int x = u * S; x < (u + 1) * S; ++x) inMask += mask.at(x, y), acc += e.at(x, y);
                if (inMask * 2 < S * S) continue;
                float val = std::clamp(acc / (S * S) / rms / 2.5f, -1.f, 1.f);
                out.ridge[static_cast<size_t>(v) * out.rdW + u] = static_cast<uint8_t>(std::lround(128 + 126 * val));
            }
    }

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
        double qs = 0;
        long qn = 0;
        for (size_t i = 0; i < qual.d.size(); ++i)
            if (mask.d[i]) qs += qual.d[i], ++qn;
        stats->clarity = static_cast<float>(qn ? qs / qn : 0);
    }
    return true;
}

}  // namespace fp

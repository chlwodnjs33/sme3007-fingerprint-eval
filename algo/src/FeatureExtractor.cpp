#include "fp/FeatureExtractor.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "GaborFilterBank.h"
#include "Image.h"
#include "ImageProcessing.h"
#include "MinutiaDetector.h"
#include "fp/Geometry.h"

namespace fp {

using namespace imaging;

namespace {

// ================================================================== 단계별 영상 처리 함수
// 지역 평균과 표준편차로 밝기·대비를 맞춘다 (결과는 대략 -3..3)
FloatImage normalize(const FloatImage& img, int radius) {
    FloatImage mean, meanSquare, square(img.width(), img.height());
    for (size_t i = 0; i < img.size(); ++i) square[i] = img[i] * img[i];
    boxMean(img, mean, radius);
    boxMean(square, meanSquare, radius);
    FloatImage n(img.width(), img.height());
    for (size_t i = 0; i < img.size(); ++i) {
        const float sd = std::sqrt(std::max(0.f, meanSquare[i] - mean[i] * mean[i]));
        n[i] = std::clamp((img[i] - mean[i]) / (sd + 4.f), -3.f, 3.f);
    }
    return n;
}

// 기울기 구조 텐서로 융선 방향(theta, [0, pi))과 방향 일관성(coherence, 0..1)을 구한다
void estimateOrientation(const FloatImage& n, float sigma, FloatImage& theta, FloatImage& coherence) {
    FloatImage g = n;
    gaussianBlur(g, 1.0f);
    FloatImage gx, gy;
    sobel(g, gx, gy);
    FloatImage gxx(n.width(), n.height()), gyy(n.width(), n.height()), gxy(n.width(), n.height());
    for (size_t i = 0; i < n.size(); ++i) {
        gxx[i] = gx[i] * gx[i];
        gyy[i] = gy[i] * gy[i];
        gxy[i] = gx[i] * gy[i];
    }
    gaussianBlur(gxx, sigma);
    gaussianBlur(gyy, sigma);
    gaussianBlur(gxy, sigma);
    theta = FloatImage(n.width(), n.height());
    coherence = FloatImage(n.width(), n.height());
    for (size_t i = 0; i < n.size(); ++i) {
        const float a = gxx[i] - gyy[i], b = 2 * gxy[i];
        float t = 0.5f * std::atan2(b, a) + kPi / 2;  // 융선 방향 = 기울기 방향 + 90도
        if (t >= kPi) t -= kPi;
        theta[i] = t;
        coherence[i] = std::sqrt(a * a + b * b) / (gxx[i] + gyy[i] + 1e-6f);
    }
}

// 2차 방향 평활: 지역 방향과 크게 흐린 방향장을 섞는다 (일관성이 높을수록 지역 방향을 믿는다)
void smoothOrientation(FloatImage& theta, const FloatImage& coh, float sigma) {
    FloatImage sx(theta.width(), theta.height()), sy(theta.width(), theta.height());
    for (size_t i = 0; i < theta.size(); ++i) {
        sx[i] = coh[i] * std::cos(2 * theta[i]);
        sy[i] = coh[i] * std::sin(2 * theta[i]);
    }
    gaussianBlur(sx, sigma);
    gaussianBlur(sy, sigma);
    for (size_t i = 0; i < theta.size(); ++i) {
        const float c = std::clamp(coh[i], 0.f, 1.f);
        const float length = std::hypot(sx[i], sy[i]) + 1e-6f;
        const float ax = c * std::cos(2 * theta[i]) + (1 - c) * sx[i] / length;
        const float ay = c * std::sin(2 * theta[i]) + (1 - c) * sy[i] / length;
        float t = 0.5f * std::atan2(ay, ax);
        if (t < 0) t += kPi;
        if (t >= kPi) t -= kPi;
        theta[i] = t;
    }
}

// 지문 영역 분리: 블록별 밝기 표준편차와 방향 일관성으로 융선이 있는 블록을 고른다
ByteImage segment(const FloatImage& img, const FloatImage& coh, const Params& p) {
    const int B = std::max(4, p.segBlock);
    const int bw = (img.width() + B - 1) / B, bh = (img.height() + B - 1) / B;
    FloatImage blockStd(bw, bh), blockCoh(bw, bh);
    std::vector<float> all;
    for (int by = 0; by < bh; ++by)
        for (int bx = 0; bx < bw; ++bx) {
            double s = 0, s2 = 0, c = 0;
            int n = 0;
            for (int y = by * B; y < std::min(img.height(), (by + 1) * B); ++y)
                for (int x = bx * B; x < std::min(img.width(), (bx + 1) * B); ++x) {
                    const float v = img(x, y);
                    s += v, s2 += v * v, c += coh(x, y), ++n;
                }
            const double m = s / n;
            const float sd = static_cast<float>(std::sqrt(std::max(0.0, s2 / n - m * m)));
            blockStd(bx, by) = sd;
            blockCoh(bx, by) = static_cast<float>(c / n);
            all.push_back(sd);
        }
    std::sort(all.begin(), all.end());
    const float p90 = all[static_cast<size_t>(0.9 * (all.size() - 1))];
    const float threshold = p.segStdRatio * p90;

    ByteImage blocks(bw, bh);
    for (size_t i = 0; i < blocks.size(); ++i) blocks[i] = blockStd[i] > threshold && blockCoh[i] >= p.segCohMin;
    dilate3(blocks), erode3(blocks);  // 닫힘
    erode3(blocks), dilate3(blocks);  // 열림
    keepLargestComponent(blocks);
    fillHoles(blocks);

    // 블록 결과를 화소 크기로 부드럽게 늘린다
    FloatImage blockValue(bw, bh);
    for (size_t i = 0; i < blocks.size(); ++i) blockValue[i] = blocks[i];
    ByteImage mask(img.width(), img.height());
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            mask(x, y) = bilinear(blockValue, (x + 0.5f) / B - 0.5f, (y + 0.5f) / B - 0.5f) >= 0.5f;
    return mask;
}

// 융선 간격(wavelength): 블록마다 융선에 수직인 방향의 밝기 단면에서 봉우리 간격을 재고 중앙값을 쓴다
float estimateWavelength(const FloatImage& n, const ByteImage& mask, const FloatImage& theta, const FloatImage& coh, int B,
                         FloatImage* blockWavelength) {
    std::vector<float> lams;
    if (blockWavelength) *blockWavelength = FloatImage((n.width() + B - 1) / B, (n.height() + B - 1) / B, 0.f);
    const int L = 2 * B, W = B;
    std::vector<float> s(L), t(L);
    for (int cy = B / 2; cy < n.height(); cy += B)
        for (int cx = B / 2; cx < n.width(); cx += B) {
            if (!mask(cx, cy) || coh(cx, cy) < 0.4f) continue;
            const float th = theta(cx, cy);
            const float dx = std::cos(th), dy = std::sin(th), nx = -dy, ny = dx;
            for (int k = 0; k < L; ++k) {
                float acc = 0;
                for (int m = -W / 2; m < W / 2; ++m) acc += bilinear(n, cx + (k - L / 2) * nx + m * dx, cy + (k - L / 2) * ny + m * dy);
                t[k] = acc / W;
            }
            for (int k = 0; k < L; ++k) s[k] = 0.25f * t[std::max(0, k - 1)] + 0.5f * t[k] + 0.25f * t[std::min(L - 1, k + 1)];
            int first = -1, last = -1, peaks = 0;
            for (int k = 1; k < L - 1; ++k)
                if (s[k] > s[k - 1] && s[k] >= s[k + 1]) {
                    if (first < 0) first = k;
                    last = k;
                    ++peaks;
                }
            if (peaks >= 2) {
                const float lam = float(last - first) / (peaks - 1);
                if (lam >= 4 && lam <= 20) {
                    lams.push_back(lam);
                    if (blockWavelength) (*blockWavelength)(cx / B, cy / B) = lam;
                }
            }
        }
    if (lams.size() < 3) return 9.f;
    std::nth_element(lams.begin(), lams.begin() + lams.size() / 2, lams.end());
    return std::clamp(lams[lams.size() / 2], 5.f, 16.f);
}

// 블록별 융선 간격 → 화소별 지도 (빈 곳 채우기, 평활, 확대)
FloatImage wavelengthMap(FloatImage blocks, float global, int B, int w, int h) {
    FloatImage value(blocks.width(), blocks.height()), weight(blocks.width(), blocks.height());
    for (size_t i = 0; i < blocks.size(); ++i) {
        const bool has = blocks[i] > 0;
        value[i] = has ? std::clamp(blocks[i], 0.7f * global, 1.4f * global) : 0.f;
        weight[i] = has;
    }
    gaussianBlur(value, 1.5f);
    gaussianBlur(weight, 1.5f);
    for (size_t i = 0; i < blocks.size(); ++i) {
        const float a = std::min(1.f, weight[i] * 2.f);  // 추정이 드문 곳은 전체 값으로
        blocks[i] = weight[i] > 1e-3f ? a * (value[i] / weight[i]) + (1 - a) * global : global;
    }
    FloatImage out(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) out(x, y) = bilinear(blocks, (x + 0.5f) / B - 0.5f, (y + 0.5f) / B - 0.5f);
    return out;
}

// 지역 융선 선명도: 정규화 영상과 Gabor 응답의 정규화 상관 (선명한 융선 1 근처, 잡음·번짐 0 근처)
FloatImage clarityMap(const FloatImage& n, const FloatImage& e, const ByteImage& mask, int radius) {
    FloatImage ne(n.width(), n.height()), nn(n.width(), n.height()), ee(n.width(), n.height());
    for (size_t i = 0; i < n.size(); ++i) {
        const float a = mask[i] ? n[i] : 0.f, b = mask[i] ? e[i] : 0.f;
        ne[i] = a * b, nn[i] = a * a, ee[i] = b * b;
    }
    FloatImage meanNE, meanNN, meanEE;
    boxMean(ne, meanNE, radius);
    boxMean(nn, meanNN, radius);
    boxMean(ee, meanEE, radius);
    FloatImage q(n.width(), n.height(), 0.f);
    for (size_t i = 0; i < n.size(); ++i) q[i] = std::max(0.f, meanNE[i]) / (std::sqrt(meanNN[i] * meanEE[i]) + 1e-6f);
    return q;
}

// 방향별 Gabor 필터링. lamMap이 있으면 0.5 px 간격의 융선 간격마다 필터 묶음을 따로 쓴다.
FloatImage gaborEnhance(const FloatImage& n, const ByteImage& mask, const FloatImage& theta, float lam, const Params& p,
                        const FloatImage* lamMap) {
    const float step = 0.5f;
    std::vector<GaborFilterBank> banks;
    float lamMin = lam, lamMax = lam;
    if (lamMap) {
        for (float v : *lamMap) lamMin = std::min(lamMin, v), lamMax = std::max(lamMax, v);
        for (float L = lamMin; L <= lamMax + 0.5f * step; L += step) banks.emplace_back(L, p);
    } else {
        banks.emplace_back(lam, p);
    }
    int radius = 0;
    for (const GaborFilterBank& b : banks) radius = std::max(radius, b.radius());
    // 테두리를 늘린 복사본: 안쪽 반복문에서 경계 검사를 하지 않기 위해
    const int pw = n.width() + 2 * radius;
    std::vector<float> pad(static_cast<size_t>(pw) * (n.height() + 2 * radius));
    for (int y = 0; y < n.height() + 2 * radius; ++y)
        for (int x = 0; x < pw; ++x) pad[(size_t)y * pw + x] = n.clamped(x - radius, y - radius);

    const int bankCount = static_cast<int>(banks.size());
    const int orientations = banks.front().orientations();
    FloatImage e(n.width(), n.height(), 0.f);
    for (int y = 0; y < n.height(); ++y)
        for (int x = 0; x < n.width(); ++x) {
            if (!mask(x, y)) continue;
            const int bi = lamMap ? std::clamp(static_cast<int>(std::lround(((*lamMap)(x, y) - lamMin) / step)), 0, bankCount - 1) : 0;
            const int b = static_cast<int>(std::lround(theta(x, y) / kPi * orientations)) % orientations;
            e(x, y) = banks[bi].response(pad, pw, radius, x, y, b);
        }
    return e;
}

// ================================================================== 추출 파이프라인
// 추출 한 번 동안의 중간 영상을 멤버로 들고, 단계별 멤버 함수를 차례로 부른다.
class ExtractionPipeline {
public:
    ExtractionPipeline(const Params& params, const uint8_t* pixels, int width, int height);
    FingerprintTemplate run(ExtractStats* stats, ExtractDebug* debug);

private:
    void enhance();          // 방향 추정, 배경 분리, 융선 간격, Gabor 강화
    void thin();             // 이진화와 세선화
    void findMinutiae();     // 특징점 검출과 거짓 특징점 제거
    void storeOrientationField(FingerprintTemplate& t) const;
    void storeRidgeImage(FingerprintTemplate& t) const;
    void fillDebug(ExtractDebug& debug) const;
    void fillStats(ExtractStats& stats) const;

    const Params& m_p;
    int m_width, m_height;
    FloatImage m_image, m_normalized;
    FloatImage m_theta, m_coherence, m_firstTheta;  // 최종 방향, 1차 일관성, 1차 평활 방향
    ByteImage m_mask;
    float m_wavelength = 0;
    FloatImage m_enhanced;
    ByteImage m_binary, m_skeleton;
    FloatImage m_quality;
    std::vector<Minutia> m_rawMinutiae, m_minutiae;
};

ExtractionPipeline::ExtractionPipeline(const Params& params, const uint8_t* pixels, int width, int height)
    : m_p(params), m_width(width), m_height(height), m_image(width, height) {
    for (size_t i = 0; i < m_image.size(); ++i) m_image[i] = pixels[i];
}

FingerprintTemplate ExtractionPipeline::run(ExtractStats* stats, ExtractDebug* debug) {
    enhance();
    thin();
    findMinutiae();
    if (debug) fillDebug(*debug);  // 실패해도 시각화 도구가 중간 영상을 볼 수 있게 먼저 채운다
    if (stats) fillStats(*stats);
    // 빈 영상, 잡음 영상처럼 지문이 아닌 입력은 템플릿을 만들지 않고 실패로 알린다 (KISA 규격의 등록 실패, FTE)
    if (static_cast<int>(m_minutiae.size()) < m_p.minMinutiae)
        throw ExtractError("not a usable fingerprint: only " + std::to_string(m_minutiae.size()) + " minutiae found");
    FingerprintTemplate t;
    t.width = m_width;
    t.height = m_height;
    t.minutiae = m_minutiae;
    storeOrientationField(t);
    storeRidgeImage(t);
    return t;
}

void ExtractionPipeline::enhance() {
    const Params& p = m_p;
    m_normalized = normalize(m_image, p.normRadius);
    estimateOrientation(m_normalized, p.oriSigma, m_theta, m_coherence);
    m_mask = segment(m_image, m_coherence, p);
    if (p.oriSigma2 > 0) smoothOrientation(m_theta, m_coherence, p.oriSigma2);
    m_firstTheta = m_theta;  // 1차 평활 방향장 (특징점 방향과 방향장 템플릿에 사용)

    FloatImage blockWavelength;
    m_wavelength = estimateWavelength(m_normalized, m_mask, m_theta, m_coherence, p.segBlock, &blockWavelength);
    FloatImage lamMap;
    if (p.localFreq) lamMap = wavelengthMap(blockWavelength, m_wavelength, p.segBlock, m_width, m_height);
    const FloatImage* lm = p.localFreq ? &lamMap : nullptr;
    m_enhanced = gaborEnhance(m_normalized, m_mask, m_theta, m_wavelength, p, lm);
    for (int pass = 1; pass < p.enhPasses; ++pass) {
        // 강화 영상(기울기가 더 깨끗함)에서 방향을 다시 구하고, 원래 영상을 다시 필터링한다
        const FloatImage en = normalize(m_enhanced, p.normRadius);
        FloatImage theta2, coherence2;
        estimateOrientation(en, p.oriSigmaPass2, theta2, coherence2);
        if (p.oriSigma2 > 0) smoothOrientation(theta2, coherence2, p.oriSigma2);
        m_theta = theta2;
        m_enhanced = gaborEnhance(m_normalized, m_mask, m_theta, m_wavelength, p, lm);
    }
}

void ExtractionPipeline::thin() {
    ByteImage ridge(m_width, m_height);
    for (size_t i = 0; i < ridge.size(); ++i) ridge[i] = m_mask[i] && m_enhanced[i] < 0.f;  // 융선 = 응답이 음수
    const int minArea = static_cast<int>(m_wavelength * m_wavelength * 0.5f);
    removeSmallComponents(ridge, 1, minArea);  // 작은 점
    removeSmallComponents(ridge, 0, minArea);  // 땀구멍, 융선 안의 작은 구멍
    for (size_t i = 0; i < ridge.size(); ++i) ridge[i] &= m_mask[i];
    m_binary = ridge;
    zhangSuenThin(ridge);
    m_skeleton = std::move(ridge);
}

void ExtractionPipeline::findMinutiae() {
    const FloatImage distance = chamferDistance(m_mask);
    m_quality = clarityMap(m_normalized, m_enhanced, m_mask, std::max(2, static_cast<int>(std::lround(m_p.qualRadius * m_wavelength))));
    const MinutiaDetector detector(m_p, m_wavelength);
    m_rawMinutiae = detector.detect(m_skeleton, distance, m_coherence, m_quality, m_p.minuDirField == 1 ? m_firstTheta : m_theta);
    m_minutiae = detector.removeFalse(m_rawMinutiae);
}

// 블록 방향장 (선명도로 가중한 2배각 평균): 방향장 매칭에 쓴다
void ExtractionPipeline::storeOrientationField(FingerprintTemplate& t) const {
    const int B = std::clamp(m_p.ofBlock, 4, 64);
    const FloatImage& field = m_p.ofSource == 1 ? m_firstTheta : m_theta;
    t.ofBlock = B;
    t.ofW = (m_width + B - 1) / B;
    t.ofH = (m_height + B - 1) / B;
    t.ofDir.assign(static_cast<size_t>(t.ofW) * t.ofH, 255);
    t.ofQual.assign(t.ofDir.size(), 0);
    for (int by = 0; by < t.ofH; ++by)
        for (int bx = 0; bx < t.ofW; ++bx) {
            double sx = 0, sy = 0, q = 0;
            int inMask = 0, count = 0;
            for (int y = by * B; y < std::min(m_height, (by + 1) * B); ++y)
                for (int x = bx * B; x < std::min(m_width, (bx + 1) * B); ++x) {
                    ++count;
                    if (!m_mask(x, y)) continue;
                    ++inMask;
                    const float w = m_quality(x, y) + 0.05f;
                    sx += w * std::cos(2 * field(x, y)), sy += w * std::sin(2 * field(x, y));
                    q += m_quality(x, y);
                }
            if (inMask * 2 < count) continue;  // 절반 이상이 배경이면 배경 블록
            float angle = 0.5f * static_cast<float>(std::atan2(sy, sx));
            if (angle < 0) angle += kPi;
            const size_t k = static_cast<size_t>(by) * t.ofW + bx;
            t.ofDir[k] = static_cast<uint8_t>(std::lround(angle / kPi * 180.f) % 180);
            t.ofQual[k] = static_cast<uint8_t>(std::clamp(q / inMask, 0.0, 1.0) * 255);
        }
}

// 축소한 강화 융선 영상: 융선 패턴 상관 매칭에 쓴다
void ExtractionPipeline::storeRidgeImage(FingerprintTemplate& t) const {
    if (m_p.rdScale <= 0) return;
    const int S = std::clamp(m_p.rdScale, 1, 8);
    t.rdScale = S;
    t.rdW = m_width / S;
    t.rdH = m_height / S;
    double sumSquares = 0;
    long count = 0;
    for (size_t i = 0; i < m_enhanced.size(); ++i)
        if (m_mask[i]) sumSquares += double(m_enhanced[i]) * m_enhanced[i], ++count;
    const float rms = static_cast<float>(std::sqrt(sumSquares / std::max(1L, count))) + 1e-6f;
    t.ridge.assign(static_cast<size_t>(t.rdW) * t.rdH, 0);
    for (int v = 0; v < t.rdH; ++v)
        for (int u = 0; u < t.rdW; ++u) {
            float acc = 0;
            int inMask = 0;
            for (int y = v * S; y < (v + 1) * S; ++y)
                for (int x = u * S; x < (u + 1) * S; ++x) inMask += m_mask(x, y), acc += m_enhanced(x, y);
            if (inMask * 2 < S * S) continue;
            const float value = std::clamp(acc / (S * S) / rms / 2.5f, -1.f, 1.f);
            t.ridge[static_cast<size_t>(v) * t.rdW + u] = static_cast<uint8_t>(std::lround(128 + 126 * value));
        }
}

void ExtractionPipeline::fillDebug(ExtractDebug& d) const {
    const size_t N = m_image.size();
    d.mask.resize(N), d.enhanced.resize(N), d.binary.resize(N), d.skeleton.resize(N);
    d.orientation.resize(N), d.coherence.resize(N);
    float emax = 1e-6f;
    for (float v : m_enhanced) emax = std::max(emax, std::fabs(v));
    for (size_t i = 0; i < N; ++i) {
        d.mask[i] = m_mask[i] ? 255 : 0;
        d.enhanced[i] = static_cast<uint8_t>(std::clamp(128.f + 127.f * m_enhanced[i] / emax, 0.f, 255.f));
        d.binary[i] = m_binary[i] ? 255 : 0;
        d.skeleton[i] = m_skeleton[i] ? 255 : 0;
        d.orientation[i] = static_cast<uint8_t>(m_theta[i] / kPi * 255.f);
        d.coherence[i] = static_cast<uint8_t>(std::clamp(m_coherence[i], 0.f, 1.f) * 255.f);
    }
    d.rawMinutiae = m_rawMinutiae;
}

void ExtractionPipeline::fillStats(ExtractStats& s) const {
    s.wavelength = m_wavelength;
    s.foregroundPct = static_cast<int>(100.0 * std::accumulate(m_mask.begin(), m_mask.end(), 0) / m_mask.size());
    s.rawMinutiae = static_cast<int>(m_rawMinutiae.size());
    double sum = 0;
    long count = 0;
    for (size_t i = 0; i < m_quality.size(); ++i)
        if (m_mask[i]) sum += m_quality[i], ++count;
    s.clarity = static_cast<float>(count ? sum / count : 0);
}
}  // namespace

// ================================================================== FeatureExtractor
FingerprintTemplate FeatureExtractor::extract(const uint8_t* pixels, int width, int height, ExtractStats* stats,
                                              ExtractDebug* debug) const {
    if (!pixels) throw ExtractError("no image");
    if (width < 32 || height < 32) throw ExtractError("image too small");
    ExtractionPipeline pipeline(m_params, pixels, width, height);
    return pipeline.run(stats, debug);
}

}  // namespace fp

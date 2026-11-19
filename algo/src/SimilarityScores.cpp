#include "SimilarityScores.h"

#include <algorithm>
#include <cmath>

namespace fp {

double orientationSimilarity(const PreparedTemplate& A, const PreparedTemplate& B, const AlignmentMap& aToB, const Params& p,
                             double* overlapFraction) {
    if (A.ofValid == 0 || B.ofValid == 0) return 0;
    double weightSum = 0, agreementSum = 0;
    int overlap = 0;
    for (int by = 0; by < A.ofH; ++by)
        for (int bx = 0; bx < A.ofW; ++bx) {
            const size_t ka = static_cast<size_t>(by) * A.ofW + bx;
            if (A.ofDir[ka] == 255) continue;
            // A 블록 중심을 B로 옮겨 그곳의 B 블록과 비교
            float localRotation = 0;
            const Point2 q = aToB.toB((bx + 0.5f) * A.ofBlock, (by + 0.5f) * A.ofBlock, &localRotation);
            const int ix = static_cast<int>(std::floor(q.x / B.ofBlock)), iy = static_cast<int>(std::floor(q.y / B.ofBlock));
            if (ix < 0 || iy < 0 || ix >= B.ofW || iy >= B.ofH) continue;
            const size_t kb = static_cast<size_t>(iy) * B.ofW + ix;
            if (B.ofDir[kb] == 255) continue;
            ++overlap;
            const float d = aToB.blockAngleDifference(A.ofDir[ka], B.ofDir[kb], localRotation);
            const float w = (A.ofQual[ka] / 255.f) * (B.ofQual[kb] / 255.f) + 1e-3f;  // 선명한 블록일수록 크게
            weightSum += w;
            agreementSum += w * std::cos(2 * d);  // 방향은 180도 주기이므로 2배각
        }
    if (overlap == 0 || weightSum <= 0) return 0;
    const double agreement = std::max(0.0, agreementSum / weightSum);
    const double fraction = double(overlap) / std::min(A.ofValid, B.ofValid);
    if (overlapFraction) *overlapFraction = fraction;
    return agreement * std::min(1.0, fraction / std::max(1e-3f, p.ofMinOverlap));  // 겹친 부분이 적으면 감점
}

double ridgeSimilarity(const PreparedTemplate& A, const PreparedTemplate& B, const AlignmentMap& aToB, const Params& p, int S) {
    if (A.rdValid == 0 || B.rdValid == 0 || A.rdScale <= 0 || B.rdScale <= 0) return 0;
    const int W = A.rdW, H = A.rdH;
    const float sa = static_cast<float>(A.rdScale), sb = static_cast<float>(B.rdScale);

    // 1) B의 융선 영상을 A 좌표계로 옮긴다 (쌍선형 보간)
    std::vector<float> warped(static_cast<size_t>(W) * H, 0.f);
    std::vector<uint8_t> warpedValid(warped.size(), 0);
    for (int v = 0; v < H; ++v)
        for (int u = 0; u < W; ++u) {
            const Point2 q = aToB.toB((u + 0.5f) * sa, (v + 0.5f) * sa);
            const float xb = q.x / sb - 0.5f, yb = q.y / sb - 0.5f;
            const int x0 = static_cast<int>(std::floor(xb)), y0 = static_cast<int>(std::floor(yb));
            if (x0 < 0 || y0 < 0 || x0 + 1 >= B.rdW || y0 + 1 >= B.rdH) continue;
            const uint8_t* r0 = &B.ridge[static_cast<size_t>(y0) * B.rdW + x0];
            const uint8_t* r1 = r0 + B.rdW;
            if (!r0[0] || !r0[1] || !r1[0] || !r1[1]) continue;
            const float fx = xb - x0, fy = yb - y0;
            const float value = (1 - fy) * ((1 - fx) * r0[0] + fx * r0[1]) + fy * ((1 - fx) * r1[0] + fx * r1[1]);
            const size_t k = static_cast<size_t>(v) * W + u;
            warped[k] = value - 128.f;
            warpedValid[k] = 1;
        }

    // 2) 블록마다 작은 이동(-S..S)을 시도해 가장 높은 정규화 상관을 고른다 (남은 변형 흡수)
    const int Bk = std::max(4, p.rdBlock);
    double weightSum = 0, correlationSum = 0;
    int overlap = 0, blocksA = 0;
    for (int by = 0; by + Bk <= H; by += Bk)
        for (int bx = 0; bx + Bk <= W; bx += Bk) {
            int countA = 0;
            for (int v = by; v < by + Bk; ++v)
                for (int u = bx; u < bx + Bk; ++u) countA += A.ridge[static_cast<size_t>(v) * W + u] != 0;
            if (countA * 4 < Bk * Bk * 3) continue;  // A 블록의 3/4 이상이 지문이어야
            ++blocksA;
            double best = -2;
            int bestN = 0;
            for (int dy = -S; dy <= S; ++dy)
                for (int dx = -S; dx <= S; ++dx) {
                    double s1 = 0, s2 = 0, saa = 0, sbb = 0, sab = 0;
                    int n = 0;
                    for (int v = by; v < by + Bk; ++v) {
                        const int vv = v + dy;
                        if (vv < 0 || vv >= H) continue;
                        for (int u = bx; u < bx + Bk; ++u) {
                            const int uu = u + dx;
                            if (uu < 0 || uu >= W) continue;
                            const size_t ka = static_cast<size_t>(v) * W + u, kb = static_cast<size_t>(vv) * W + uu;
                            if (!A.ridge[ka] || !warpedValid[kb]) continue;
                            const float a = A.ridge[ka] - 128.f, b = warped[kb];
                            s1 += a, s2 += b, saa += a * a, sbb += b * b, sab += a * b;
                            ++n;
                        }
                    }
                    if (n * 2 < Bk * Bk) continue;
                    const double covariance = sab - s1 * s2 / n, varianceA = saa - s1 * s1 / n, varianceB = sbb - s2 * s2 / n;
                    if (varianceA <= 1e-6 || varianceB <= 1e-6) continue;
                    const double r = covariance / std::sqrt(varianceA * varianceB);
                    if (r > best) best = r, bestN = n;
                }
            if (best < -1) continue;
            ++overlap;
            weightSum += bestN;
            correlationSum += bestN * best;
        }
    if (overlap == 0 || weightSum <= 0) return 0;
    const double correlation = std::max(0.0, correlationSum / weightSum);
    const double blocksB = double(B.rdValid) * (sb * sb) / (sa * sa) / (Bk * Bk);
    const double fraction = overlap / std::max(1.0, std::min<double>(blocksA, blocksB));
    return correlation * std::min(1.0, fraction / std::max(1e-3f, p.ofMinOverlap));
}

}  // namespace fp

#include "MinutiaPairing.h"

#include <algorithm>
#include <cmath>

namespace fp {

PairResult MinutiaPairing::greedyPairs(std::vector<Candidate>& cs, const std::vector<Minutia>& A, const std::vector<Minutia>& B) {
    std::sort(cs.begin(), cs.end(), [](const Candidate& a, const Candidate& b) { return a.distance < b.distance; });
    std::vector<char> usedA(A.size(), 0), usedB(B.size(), 0);
    PairResult result;
    for (const Candidate& c : cs) {
        if (usedA[c.i] || usedB[c.j]) continue;
        usedA[c.i] = usedB[c.j] = 1;
        ++result.count;
        result.pointsA.push_back({A[c.i].x, A[c.i].y});
        result.pointsB.push_back({B[c.j].x, B[c.j].y});
    }
    return result;
}

PairResult MinutiaPairing::rigid(const std::vector<Minutia>& A, const std::vector<Minutia>& B, const RigidTransform& T,
                                 Point2 anchor, const Params& p) {
    std::vector<Candidate> cs;
    std::vector<Point2> moved(B.size());
    for (size_t j = 0; j < B.size(); ++j) moved[j] = T.apply(B[j].x, B[j].y);
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < B.size(); ++j) {
            const float dx = A[i].x - moved[j].x, dy = A[i].y - moved[j].y;
            const float d = std::sqrt(dx * dx + dy * dy);
            const float r = std::hypot(A[i].x - anchor.x, A[i].y - anchor.y);
            if (d > p.mccPairDist + p.mccPairDistK * r) continue;
            if (std::fabs(angleDiff(A[i].theta, B[j].theta + T.rot)) > p.mccPairAngle) continue;
            cs.push_back({d, static_cast<int>(i), static_cast<int>(j)});
        }
    return greedyPairs(cs, A, B);
}

PairResult MinutiaPairing::elastic(const std::vector<Minutia>& A, const std::vector<Minutia>& B, const ElasticAlignmentMap& W,
                                   float tolerance, float angleTolerance) {
    std::vector<Candidate> cs;
    for (size_t i = 0; i < A.size(); ++i) {
        float r = 0;
        const Point2 q = W.toB(A[i].x, A[i].y, &r);
        for (size_t j = 0; j < B.size(); ++j) {
            const float d = std::hypot(q.x - B[j].x, q.y - B[j].y);
            if (d > tolerance) continue;
            if (std::fabs(angleDiff(A[i].theta + r, B[j].theta)) > angleTolerance) continue;
            cs.push_back({d, static_cast<int>(i), static_cast<int>(j)});
        }
    }
    return greedyPairs(cs, A, B);
}

std::vector<RigidTransform> MinutiaPairing::houghCandidates(const PreparedTemplate& A, const PreparedTemplate& B, const Params& p) {
    std::vector<RigidTransform> out;
    if (p.houghPeaks <= 0 || A.minutiae.empty() || B.minutiae.empty()) return out;
    const float rotStep = p.houghRotStep * kPi / 180.f, tStep = p.houghTStep;
    const float maxRot = p.houghMaxRot * kPi / 180.f;
    const int nr = 2 * static_cast<int>(std::ceil(maxRot / rotStep)) + 1;
    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    for (const Minutia& m : A.minutiae) minx = std::min(minx, m.x), maxx = std::max(maxx, m.x), miny = std::min(miny, m.y), maxy = std::max(maxy, m.y);
    float bmax = 0;
    for (const Minutia& m : B.minutiae) bmax = std::max(bmax, std::hypot(m.x, m.y));
    const float x0 = minx - bmax - tStep, y0 = miny - bmax - tStep;
    const int nx = static_cast<int>((maxx + bmax + tStep - x0) / tStep) + 1;
    const int ny = static_cast<int>((maxy + bmax + tStep - y0) / tStep) + 1;
    // 투표함 (회전 x 이동 x 이동)
    std::vector<float> votes(static_cast<size_t>(nr) * nx * ny, 0.f);
    std::vector<float> rotationSum(votes.size(), 0.f);
    auto cell = [&](int r, int ix, int iy) { return (static_cast<size_t>(r) * ny + iy) * nx + ix; };
    for (const Minutia& ma : A.minutiae)
        for (const Minutia& mb : B.minutiae) {
            const float rot = angleDiff(ma.theta, mb.theta);
            if (std::fabs(rot) > maxRot) continue;
            const float c = std::cos(rot), s = std::sin(rot);
            const float tx = ma.x - (c * mb.x - s * mb.y), ty = ma.y - (s * mb.x + c * mb.y);
            const int r = static_cast<int>(std::lround((rot + maxRot) / rotStep));
            const int ix = static_cast<int>((tx - x0) / tStep), iy = static_cast<int>((ty - y0) / tStep);
            if (r < 0 || r >= nr || ix < 0 || iy < 0 || ix >= nx || iy >= ny) continue;
            const float w = ma.type == mb.type ? 1.f : 0.5f;
            votes[cell(r, ix, iy)] += w;
            rotationSum[cell(r, ix, iy)] += w * rot;
        }
    // 3x3x3 이웃 합으로 봉우리를 고르고, 이미 고른 봉우리 바로 옆은 건너뛴다
    auto neighbourhood = [&](int r, int ix, int iy) {
        float v = 0;
        for (int dr = -1; dr <= 1; ++dr)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int rr = r + dr, xx = ix + dx, yy = iy + dy;
                    if (rr < 0 || rr >= nr || xx < 0 || yy < 0 || xx >= nx || yy >= ny) continue;
                    v += votes[cell(rr, xx, yy)];
                }
        return v;
    };
    struct Peak {
        float value;
        int r, ix, iy;
    };
    std::vector<Peak> peaks;
    for (int r = 0; r < nr; ++r)
        for (int iy = 0; iy < ny; ++iy)
            for (int ix = 0; ix < nx; ++ix)
                if (votes[cell(r, ix, iy)] > 0) peaks.push_back({neighbourhood(r, ix, iy), r, ix, iy});
    std::sort(peaks.begin(), peaks.end(), [](const Peak& a, const Peak& b) { return a.value > b.value; });
    std::vector<Peak> chosen;
    for (const Peak& pk : peaks) {
        if (static_cast<int>(chosen.size()) >= p.houghPeaks) break;
        bool near = false;
        for (const Peak& c : chosen)
            if (std::abs(c.r - pk.r) <= 1 && std::abs(c.ix - pk.ix) <= 1 && std::abs(c.iy - pk.iy) <= 1) near = true;
        if (near) continue;
        chosen.push_back(pk);
        RigidTransform T;
        const size_t k = cell(pk.r, pk.ix, pk.iy);
        T.rot = votes[k] > 0 ? rotationSum[k] / votes[k] : -maxRot + pk.r * rotStep;
        T.c = std::cos(T.rot), T.s = std::sin(T.rot);
        T.tx = x0 + (pk.ix + 0.5f) * tStep;
        T.ty = y0 + (pk.iy + 0.5f) * tStep;
        out.push_back(T);
    }
    return out;
}

}  // namespace fp

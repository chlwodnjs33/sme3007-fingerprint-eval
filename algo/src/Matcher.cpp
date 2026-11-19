// MCC 매처 (Cappelli, Ferrara, Maltoni, IEEE TPAMI 2010)의 LSS / LSS-R(이완) 국소 점수에
// 전역 짝짓기, 방향장, 융선 상관, 탄성 재채점을 결합한다.
#include "fp/Matcher.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <utility>

#include "Alignment.h"
#include "MinutiaPairing.h"
#include "SimilarityScores.h"

namespace fp {

namespace {
// 탄성(TPS) 정렬로 다시 계산한 점수
struct ElasticScores {
    bool ok = false;
    double pairing = 0, orientation = 0, ridge = 0;
    int pairs = 0;
};

// 정렬 후보와 그 짝짓기 점수
using ScoredAlignment = std::pair<RigidTransform, double>;

// 무게중심 (점마다 개수로 나눠 더한다)
Point2 centroid(const std::vector<Minutia>& ms) {
    Point2 c{0, 0};
    for (const Minutia& m : ms) c.x += m.x / ms.size(), c.y += m.y / ms.size();
    return c;
}
Point2 centroidOf(const std::vector<Point2>& points) {
    Point2 c{0, 0};
    for (const Point2& q : points) c.x += q.x / points.size(), c.y += q.y / points.size();
    return c;
}

// 한 방향(A 기준으로 B를 비교) 매칭 한 번의 계산과 중간 결과
class OneWayMatch {
public:
    OneWayMatch(const PreparedTemplate& a, const PreparedTemplate& b, const Params& p) : A(a), B(b), m_p(p) {}
    double score();

private:
    void computeLocalSimilarities();  // 실린더 쌍마다의 유사도 행렬
    void selectCandidatePairs();      // 유사도가 높은 순서로 1:1 후보 쌍
    double localScore() const;        // LSS 또는 LSS-R
    double relaxedLocalScore() const;
    double bestPairing(RigidTransform* bestAlignment, std::vector<ScoredAlignment>* all) const;
    ElasticScores elasticScores(const RigidTransform& T) const;

    const PreparedTemplate& A;
    const PreparedTemplate& B;
    const Params& m_p;
    int m_nA = 0, m_nB = 0;
    std::vector<float> m_similarity;               // nA x nB
    std::vector<std::pair<int, int>> m_pairs;      // 후보 쌍 (A 실린더, B 실린더)
    std::vector<float> m_pairSimilarity;           // 후보 쌍의 처음 유사도
    int m_pairsToUse = 0;                          // 점수에 쓰는 쌍 수 (nP)
};

void OneWayMatch::computeLocalSimilarities() {
    const int NS = m_p.mccNS, ND = m_p.mccND;
    const int minCells = static_cast<int>(std::ceil(m_p.mccMinME * A.cellsInCircle));  // 함께 유효한 칸이 이만큼은 있어야
    m_similarity.assign(static_cast<size_t>(m_nA) * m_nB, 0.f);
    for (int i = 0; i < m_nA; ++i)
        for (int j = 0; j < m_nB; ++j) {
            if (std::fabs(angleDiff(A.cylinderMinutiae[i].theta, B.cylinderMinutiae[j].theta)) > m_p.mccDeltaTheta) continue;
            const auto& va = A.cylinders[i];
            const auto& vb = B.cylinders[j];
            const auto& oa = A.cellValid[i];
            const auto& ob = B.cellValid[j];
            int cells = 0;
            float na = 0, nb = 0, dd = 0;
            for (int cell = 0; cell < NS * NS; ++cell) {
                if (!(oa[cell] && ob[cell])) continue;
                ++cells;
                for (int k = 0; k < ND; ++k) {
                    const float x = va[cell * ND + k], y = vb[cell * ND + k];
                    na += x * x, nb += y * y, dd += (x - y) * (x - y);
                }
            }
            if (cells < minCells) continue;
            const float den = std::sqrt(na) + std::sqrt(nb);
            if (den > 0) m_similarity[(size_t)i * m_nB + j] = 1.f - std::sqrt(dd) / den;  // 1 - 정규화 거리
        }
}

void OneWayMatch::selectCandidatePairs() {
    const int nmin = std::min(m_nA, m_nB);
    std::vector<int> order(m_similarity.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return m_similarity[a] > m_similarity[b]; });
    std::vector<char> usedA(m_nA, 0), usedB(m_nB, 0);
    for (int idx : order) {
        if (m_similarity[idx] <= 0 || static_cast<int>(m_pairs.size()) >= nmin) break;
        const int i = idx / m_nB, j = idx % m_nB;
        if (usedA[i] || usedB[j]) continue;
        usedA[i] = usedB[j] = 1;
        m_pairs.push_back({i, j});
        m_pairSimilarity.push_back(m_similarity[idx]);
    }
}

double OneWayMatch::localScore() const {
    if (m_p.mccRelax > 0) return relaxedLocalScore();
    // LSS: 유사도 상위 nP개의 평균
    std::vector<float> s = m_similarity;
    const int take = std::min<int>(m_pairsToUse, static_cast<int>(s.size()));
    std::partial_sort(s.begin(), s.begin() + take, s.end(), std::greater<float>());
    return std::clamp(std::accumulate(s.begin(), s.begin() + take, 0.0) / m_pairsToUse, 0.0, 1.0);
}

// LSS-R: 후보 쌍끼리의 기하 일관성(거리, 방향 차, 상대 방향)으로 유사도를 여러 번 조정한다.
// 서로 잘 맞는 쌍들은 함께 올라가고, 우연히 비슷한 쌍은 내려간다.
double OneWayMatch::relaxedLocalScore() const {
    const int nR = static_cast<int>(m_pairs.size());
    auto radialAngle = [](const Minutia& m1, const Minutia& m2) { return angleDiff(m1.theta, std::atan2(m2.y - m1.y, m2.x - m1.x)); };
    std::vector<float> rho(static_cast<size_t>(nR) * nR, 0.f);
    for (int t = 0; t < nR; ++t)
        for (int k = 0; k < nR; ++k) {
            if (t == k) continue;
            const Minutia& at = A.cylinderMinutiae[m_pairs[t].first];
            const Minutia& ak = A.cylinderMinutiae[m_pairs[k].first];
            const Minutia& bt = B.cylinderMinutiae[m_pairs[t].second];
            const Minutia& bk = B.cylinderMinutiae[m_pairs[k].second];
            const float d1 = std::fabs(std::hypot(at.x - ak.x, at.y - ak.y) - std::hypot(bt.x - bk.x, bt.y - bk.y));
            const float d2 = std::fabs(angleDiff(angleDiff(at.theta, ak.theta), angleDiff(bt.theta, bk.theta)));
            const float d3 = std::fabs(angleDiff(radialAngle(at, ak), radialAngle(bt, bk)));
            rho[(size_t)t * nR + k] = sigmoid(d1, m_p.mccRho1Mu, m_p.mccRho1Tau) * sigmoid(d2, m_p.mccRho2Mu, m_p.mccRhoTau) *
                                      sigmoid(d3, m_p.mccRho2Mu, m_p.mccRhoTau);
        }
    std::vector<float> lambda = m_pairSimilarity, next(nR);
    for (int it = 0; it < m_p.mccRelax; ++it) {
        for (int t = 0; t < nR; ++t) {
            float s = 0;
            for (int k = 0; k < nR; ++k) s += rho[(size_t)t * nR + k] * lambda[k];
            next[t] = m_p.mccWR * lambda[t] + (1 - m_p.mccWR) * (nR > 1 ? s / (nR - 1) : 0.f);
        }
        lambda.swap(next);
    }
    // 이완 후 많이 살아남은(비율이 큰) 쌍부터 nP개
    std::vector<int> idx(nR);
    std::iota(idx.begin(), idx.end(), 0);
    std::sort(idx.begin(), idx.end(), [&](int a, int b) { return lambda[a] / m_pairSimilarity[a] > lambda[b] / m_pairSimilarity[b]; });
    const int take = std::min(m_pairsToUse, nR);
    double sum = 0;
    for (int q = 0; q < take; ++q) sum += lambda[idx[q]];
    return std::clamp(sum / m_pairsToUse, 0.0, 1.0);
}

// 전역 짝짓기 점수: 정렬 후보마다 n^2 / (겹침A * 겹침B) 를 구해 가장 좋은 것.
// 후보 = MCC 상위 쌍(그 특징점이 기준점) + Hough 봉우리(짝 무게중심이 기준점)
double OneWayMatch::bestPairing(RigidTransform* bestAlignment, std::vector<ScoredAlignment>* all) const {
    struct Start {
        RigidTransform T;
        Point2 anchor;
        bool fromSeed;
    };
    std::vector<Start> starts;
    const int seedCount = std::min(static_cast<int>(m_pairs.size()), m_p.mccPairSeeds);
    for (int k = 0; k < seedCount; ++k) {
        const Minutia& ma = A.cylinderMinutiae[m_pairs[k].first];
        const Minutia& mb = B.cylinderMinutiae[m_pairs[k].second];
        starts.push_back({RigidTransform::fromPair(ma, mb), {ma.x, ma.y}, true});
    }
    const Point2 center = centroid(A.minutiae);
    for (const RigidTransform& T : MinutiaPairing::houghCandidates(A, B, m_p)) starts.push_back({T, center, false});

    double best = -1;
    for (const Start& start : starts) {
        RigidTransform T = start.T;
        Point2 anchor = start.anchor;
        PairResult pr = MinutiaPairing::rigid(A.minutiae, B.minutiae, T, anchor, m_p);
        if (pr.count >= 3) {  // 짝지은 점으로 정렬을 다듬고 다시 짝짓기
            T = RigidTransform::fit(pr.pointsA, pr.pointsB);
            if (!start.fromSeed) anchor = centroidOf(pr.pointsA);
            pr = MinutiaPairing::rigid(A.minutiae, B.minutiae, T, anchor, m_p);
        }
        // 겹침: 상대 템플릿의 영역 안에 들어가는 특징점 수
        const RigidTransform inv = T.inverse();
        int overlapA = 0, overlapB = 0;
        if (m_p.pairOverlapFg) {
            for (const Minutia& m : A.minutiae) {
                const Point2 q = inv.apply(m.x, m.y);
                overlapA += B.isForeground(q.x, q.y);
            }
            for (const Minutia& m : B.minutiae) {
                const Point2 q = T.apply(m.x, m.y);
                overlapB += A.isForeground(q.x, q.y);
            }
        } else {
            std::vector<Point2> hullB(B.hull.size()), hullA(A.hull.size());
            for (size_t k = 0; k < hullB.size(); ++k) hullB[k] = T.apply(B.hull[k].x, B.hull[k].y);
            for (size_t k = 0; k < hullA.size(); ++k) hullA[k] = inv.apply(A.hull[k].x, A.hull[k].y);
            for (const Minutia& m : A.minutiae) overlapA += isNearHull(hullB, {m.x, m.y}, m_p.mccPairDist);
            for (const Minutia& m : B.minutiae) overlapB += isNearHull(hullA, {m.x, m.y}, m_p.mccPairDist);
        }
        const float k0 = m_p.mccPairMinOverlap;
        const double s = double(pr.count) * pr.count / (std::max(static_cast<float>(overlapA), k0) * std::max(static_cast<float>(overlapB), k0));
        if (all) all->push_back({T, std::min(1.0, s)});
        if (s > best) {
            best = s;
            if (bestAlignment) *bestAlignment = T;
        }
    }
    return std::clamp(best, 0.0, 1.0);
}

// 강체 정렬의 짝으로 TPS를 맞추고(한 번 다듬기), 짝짓기·방향장·융선 점수를 탄성 정렬로 다시 구한다
ElasticScores OneWayMatch::elasticScores(const RigidTransform& T) const {
    ElasticScores es;
    PairResult pr = MinutiaPairing::rigid(A.minutiae, B.minutiae, T, centroid(A.minutiae), m_p);
    const int wA = A.ofW * A.ofBlock, hA = A.ofH * A.ofBlock;
    const RigidTransform inv = T.inverse();
    // TPS를 맞출 수 없으면 강체 변환을 격자로 만든 것을 그대로 쓴다 (모든 쌍을 같은 방식으로 채점)
    ElasticAlignmentMap warp(wA, hA, 8.f, [&](float x, float y) { return inv.apply(x, y); });
    if (m_p.tpsMode != 3 && pr.count >= m_p.tpsMinPairs) {
        ThinPlateSpline tps;
        for (int it = 0; it < 2; ++it) {
            if (!tps.fit(pr.pointsA, pr.pointsB, m_p.tpsLambda)) break;
            warp = ElasticAlignmentMap(wA, hA, 8.f, [&](float x, float y) { return tps.map(x, y); });
            PairResult refined = MinutiaPairing::elastic(A.minutiae, B.minutiae, warp, m_p.tpsPairDist, m_p.mccPairAngle);
            if (refined.count < m_p.tpsMinPairs) break;
            pr = refined;
        }
    }
    const PairResult finalPairs = MinutiaPairing::elastic(A.minutiae, B.minutiae, warp, m_p.tpsPairDist, m_p.mccPairAngle);
    int overlapA = 0, overlapB = 0;
    for (const Minutia& m : A.minutiae) {
        const Point2 q = warp.toB(m.x, m.y);
        overlapA += B.isForeground(q.x, q.y);
    }
    for (const Minutia& m : B.minutiae) {
        const Point2 q = T.apply(m.x, m.y);
        overlapB += A.isForeground(q.x, q.y);
    }
    const float k0 = m_p.mccPairMinOverlap;
    es.pairing = std::min(1.0, double(finalPairs.count) * finalPairs.count / (std::max(static_cast<float>(overlapA), k0) * std::max(static_cast<float>(overlapB), k0)));
    es.orientation = orientationSimilarity(A, B, warp, m_p);
    es.ridge = ridgeSimilarity(A, B, warp, m_p, m_p.tpsRdShift);
    es.pairs = finalPairs.count;
    es.ok = true;
    return es;
}

double OneWayMatch::score() {
    const Params& p = m_p;
    m_nA = static_cast<int>(A.cylinderMinutiae.size());
    m_nB = static_cast<int>(B.cylinderMinutiae.size());
    if (m_nA == 0 || m_nB == 0) return 0.0;

    // 1) MCC 국소 점수
    computeLocalSimilarities();
    const int nmin = std::min(m_nA, m_nB);
    m_pairsToUse = p.mccMinNP + static_cast<int>(std::lround(sigmoid(float(nmin), p.mccMuP, p.mccTauP) * (p.mccMaxNP - p.mccMinNP)));
    selectCandidatePairs();
    if (m_pairs.empty()) return 0.0;
    const double local = localScore();
    if (p.scoreMode == 1) return local;

    // 2) ~ 4) 정렬 후 전역 점수
    double pairing = 0, orientation = 0, ridge = 0;
    const bool needAlignment = p.mccPairW > 0 || p.ofW > 0 || p.rdW > 0 || p.scoreMode >= 2;
    if (needAlignment) {
        RigidTransform T;
        std::vector<ScoredAlignment> candidates;
        pairing = bestPairing(&T, p.alignJoint ? &candidates : nullptr);
        if (p.scoreMode == 2) return pairing;
        if (p.alignJoint && p.ofW > 0) {
            // 짝짓기 + 방향장 점수를 함께 가장 크게 하는 정렬을 고른다
            double best = -1;
            for (const ScoredAlignment& c : candidates) {
                const double o = orientationSimilarity(A, B, RigidAlignmentMap(c.first), p);
                const double v = p.mccPairW * c.second + p.ofW * o;
                if (v > best) best = v, pairing = c.second, orientation = o, T = c.first;
            }
        } else if (p.ofW > 0 || p.scoreMode == 3) {
            orientation = orientationSimilarity(A, B, RigidAlignmentMap(T), p);
        }
        if (p.scoreMode == 3) return orientation;
        if (p.scoreMode == 5) {  // 진단용: 고른 정렬에서의 겹침 비율
            double fraction = 0;
            orientationSimilarity(A, B, RigidAlignmentMap(T), p, &fraction);
            return std::min(1.0, fraction);
        }
        if (p.rdW > 0 || p.scoreMode == 4) ridge = ridgeSimilarity(A, B, RigidAlignmentMap(T), p, std::max(0, p.rdShift));
        if (p.tpsMode > 0) {
            const ElasticScores es = elasticScores(T);
            if (es.ok) {
                if (p.tpsMode == 4)
                    pairing = 0.5 * (pairing + es.pairing), orientation = 0.5 * (orientation + es.orientation), ridge = 0.5 * (ridge + es.ridge);
                else if (p.tpsMode != 2)
                    pairing = es.pairing, orientation = es.orientation, ridge = es.ridge;
                else
                    pairing = std::max(pairing, es.pairing), orientation = std::max(orientation, es.orientation), ridge = std::max(ridge, es.ridge);
            }
        }
        if (p.scoreMode == 4) return ridge;
    }

    // 가중 결합
    double s = (1 - p.mccPairW - p.ofW - p.rdW) * p.mccLocalScale * local + p.mccPairW * pairing + p.ofW * orientation + p.rdW * ridge;
    // 단조 변환: 판정 구간을 [0,1]에 고르게 펴서 소수 셋째 자리 반올림에도 해상도를 유지한다
    if (p.scoreTau > 0) s = 1.0 - std::exp(-std::max(0.0, s) / p.scoreTau);
    return std::clamp(s, 0.0, 1.0);
}
}  // namespace

double Matcher::compareOneWay(const PreparedTemplate& a, const PreparedTemplate& b) const {
    OneWayMatch match(a, b, m_params);
    return match.score();
}

double Matcher::compare(const PreparedTemplate& a, const PreparedTemplate& b) const {
    const double ab = compareOneWay(a, b);
    if (!m_params.symmetric) return ab;
    return 0.5 * (ab + compareOneWay(b, a));
}

}  // namespace fp

#include "MinutiaDetector.h"

#include <algorithm>
#include <cmath>

#include "fp/Geometry.h"

namespace fp {

namespace {
// 8방향 이웃, 동쪽부터 시계 방향. 짝수 번호가 상하좌우(4방향) 이웃이다.
const int kDX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
const int kDY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

uint8_t qualityPercent(float q) { return static_cast<uint8_t>(std::clamp(q, 0.f, 1.f) * 100); }
}  // namespace

MinutiaDetector::TraceResult MinutiaDetector::trace(const ByteImage& sk, Pixel center, Pixel start, int maxSteps) {
    // 출발점 주변(중심과 다른 갈래들)은 이미 지난 것으로 표시해 되돌아가지 않게 한다
    std::vector<Pixel> visited{center};
    for (int i = 0; i < 8; ++i) {
        const Pixel q{center.x + kDX[i], center.y + kDY[i]};
        if (!(q.x == start.x && q.y == start.y)) visited.push_back(q);
    }
    auto isVisited = [&](int x, int y) {
        for (const Pixel& v : visited)
            if (v.x == x && v.y == y) return true;
        return false;
    };
    Pixel cur = start;
    int steps = 1;
    while (steps < maxSteps) {
        Pixel candidates[8];
        int count = 0;
        for (int i = 0; i < 8; ++i) {
            const int x = cur.x + kDX[i], y = cur.y + kDY[i];
            if (sk.contains(x, y) && sk(x, y) && !isVisited(x, y)) candidates[count++] = {x, y};
        }
        if (count == 0) break;
        Pixel next = candidates[0];
        if (count == 2) {
            const bool adjacent = std::abs(candidates[0].x - candidates[1].x) <= 1 && std::abs(candidates[0].y - candidates[1].y) <= 1;
            if (!adjacent) break;  // 갈림길
            const bool firstIsFourNeighbour = candidates[0].x == cur.x || candidates[0].y == cur.y;
            next = firstIsFourNeighbour ? candidates[0] : candidates[1];
        } else if (count > 2) {
            break;  // 갈림길
        }
        visited.push_back(cur);
        for (int i = 0; i < count; ++i) visited.push_back(candidates[i]);
        cur = next;
        ++steps;
    }
    return {cur, steps};
}

float MinutiaDetector::refineDirection(float traced, int x, int y, const FloatImage& field) const {
    if (!m_params.dirFromField) return wrapTwoPi(traced);
    const float f = field(x, y);  // 방향장은 [0, pi): 추적 방향과 가까운 쪽(f 또는 f+pi)을 고른다
    return wrapTwoPi(std::fabs(angleDiff(f, traced)) <= kPi / 2 ? f : f + kPi);
}

std::vector<Minutia> MinutiaDetector::detect(const ByteImage& sk, const FloatImage& dist, const FloatImage& coh,
                                             const FloatImage& qual, const FloatImage& field) const {
    const Params& p = m_params;
    std::vector<Minutia> found;
    const float margin = p.borderMargin * m_wavelength;
    const int L = std::max(3, static_cast<int>(std::lround(p.traceLen * m_wavelength)));  // 추적 길이
    for (int y = 1; y < sk.height() - 1; ++y)
        for (int x = 1; x < sk.width() - 1; ++x) {
            if (!sk(x, y) || dist(x, y) < margin || coh(x, y) < p.minCoherence || qual(x, y) < p.qualMin) continue;
            int v[8];
            for (int i = 0; i < 8; ++i) v[i] = sk(x + kDX[i], y + kDY[i]);
            // 원형으로 이어진 1의 묶음 수 = 갈래 수
            int branches = 0;
            Pixel starts[8];
            for (int i = 0; i < 8; ++i)
                if (v[i] && !v[(i + 7) % 8]) {
                    int pick = i;  // 묶음 안에 4방향 이웃이 있으면 그것을 출발점으로
                    for (int j = i; v[j % 8] && j < i + 8; ++j)
                        if ((j % 8) % 2 == 0) {
                            pick = j % 8;
                            break;
                        }
                    starts[branches++] = {x + kDX[pick], y + kDY[pick]};
                }
            const Pixel center{x, y};
            if (branches == 1) {  // 끝점
                const TraceResult t = trace(sk, center, starts[0], L);
                if (t.steps < 0.6f * L) continue;  // 짧은 고립 조각
                Minutia m;
                m.x = float(x), m.y = float(y);
                m.theta = refineDirection(std::atan2(float(t.end.y - y), float(t.end.x - x)), x, y, field);  // 융선 몸통 쪽
                m.type = kEnding;
                m.quality = qualityPercent(qual(x, y));
                found.push_back(m);
            } else if (branches == 3) {  // 분기점
                float a[3];
                bool ok = true;
                for (int b = 0; b < 3; ++b) {
                    const TraceResult t = trace(sk, center, starts[b], L);
                    if (t.steps < 0.5f * L) {
                        ok = false;
                        break;
                    }
                    a[b] = std::atan2(float(t.end.y - y), float(t.end.x - x));
                }
                if (!ok) continue;
                // 방향이 가장 가까운 두 갈래의 가운데 방향
                int bi = 0, bj = 1;
                float best = 1e9f;
                for (int i = 0; i < 3; ++i)
                    for (int j = i + 1; j < 3; ++j) {
                        const float d = std::fabs(angleDiff(a[i], a[j]));
                        if (d < best) best = d, bi = i, bj = j;
                    }
                Minutia m;
                m.x = float(x), m.y = float(y);
                m.theta = refineDirection(std::atan2(std::sin(a[bi]) + std::sin(a[bj]), std::cos(a[bi]) + std::cos(a[bj])), x, y, field);
                m.type = kBifurcation;
                m.quality = qualityPercent(qual(x, y));
                found.push_back(m);
            }
        }
    return found;
}

std::vector<Minutia> MinutiaDetector::removeFalse(const std::vector<Minutia>& in) const {
    const Params& p = m_params;
    const float D = p.filterDist * m_wavelength, D2 = D * D;
    const float G = p.filterGap * m_wavelength, G2 = G * G;
    std::vector<char> drop(in.size(), 0);
    for (size_t i = 0; i < in.size(); ++i)
        for (size_t j = i + 1; j < in.size(); ++j) {
            const float dx = in[i].x - in[j].x, dy = in[i].y - in[j].y;
            const bool bothEndings = in[i].type == kEnding && in[j].type == kEnding;
            const float d2 = dx * dx + dy * dy;
            if (bothEndings && d2 >= D2 && d2 < G2) {
                // 긴 융선 끊김(건조하거나 점선 같은 융선): 이은 선을 따라 서로 마주 보는 끝점 쌍.
                // 끝점 방향은 융선 몸통 쪽이므로, i의 바깥 방향(theta+pi)이 j를 가리킨다.
                const float a = std::atan2(in[j].y - in[i].y, in[j].x - in[i].x);
                if (std::fabs(angleDiff(in[i].theta + kPi, a)) < 0.5f && std::fabs(angleDiff(in[j].theta, a)) < 0.5f)
                    drop[i] = drop[j] = 1;
                continue;
            }
            if (d2 >= D2) continue;
            if (bothEndings) {
                if (std::fabs(angleDiff(in[i].theta, in[j].theta)) > 2.3f) drop[i] = drop[j] = 1;  // 끊긴 융선
            } else {
                drop[i] = drop[j] = 1;  // 가시(끝점+분기점) 또는 다리/구멍(분기점+분기점)
            }
        }
    std::vector<Minutia> kept;
    for (size_t i = 0; i < in.size(); ++i)
        if (!drop[i]) kept.push_back(in[i]);
    if (static_cast<int>(kept.size()) > p.maxMinutiae) {  // 너무 많으면 품질 좋은 것만
        std::stable_sort(kept.begin(), kept.end(), [](const Minutia& a, const Minutia& b) { return a.quality > b.quality; });
        kept.resize(p.maxMinutiae);
    }
    return kept;
}

}  // namespace fp

#include "fp/PreparedTemplate.h"

#include <algorithm>
#include <cmath>

namespace fp {

PreparedTemplate::PreparedTemplate(const FingerprintTemplate& t, const Params& p) {
    std::vector<Point2> points;
    for (const Minutia& m : t.minutiae) points.push_back({m.x, m.y});
    hull = convexHull(points);
    minutiae = t.minutiae;
    ofBlock = t.ofBlock, ofW = t.ofW, ofH = t.ofH;
    ofDir = t.ofDir, ofQual = t.ofQual;
    for (uint8_t d : t.ofDir) ofValid += d != 255;
    rdScale = t.rdScale, rdW = t.rdW, rdH = t.rdH;
    ridge = t.ridge;
    for (uint8_t v : t.ridge) rdValid += v != 0;
    buildCylinders(p);
}

bool PreparedTemplate::isForeground(float x, float y) const {
    if (ofBlock <= 0) return true;
    const int bx = static_cast<int>(std::floor(x / ofBlock)), by = static_cast<int>(std::floor(y / ofBlock));
    if (bx < 0 || by < 0 || bx >= ofW || by >= ofH) return false;
    return ofDir[static_cast<size_t>(by) * ofW + bx] != 255;
}

// MCC 실린더 (Cappelli, Ferrara, Maltoni, IEEE TPAMI 2010)
// 특징점을 중심으로 반지름 R의 원판을 NS x NS 칸으로 나누고, 각 칸에 주변 특징점의 공간 기여(가우시안)와
// 방향 차이 기여(ND개 구간)를 쌓은 뒤 시그모이드로 0..1에 맞춘다.
void PreparedTemplate::buildCylinders(const Params& p) {
    const int NS = p.mccNS, ND = p.mccND;
    const float R = p.mccR, sS = p.mccSigmaS, sD = p.mccSigmaD;
    const float dS = 2 * R / NS, dD = 2 * kPi / ND;
    const float spatialNorm = 1.f / (sS * std::sqrt(2 * kPi));
    const float reach = 3 * sS;  // 이보다 먼 특징점은 기여가 거의 0

    // 실린더 지역 좌표계에서 칸 중심 위치
    std::vector<Point2> offsets(NS * NS);
    std::vector<uint8_t> inCircle(NS * NS);
    for (int a = 0; a < NS; ++a)
        for (int b = 0; b < NS; ++b) {
            const Point2 o{dS * (a - (NS - 1) / 2.f), dS * (b - (NS - 1) / 2.f)};
            offsets[b * NS + a] = o;
            inCircle[b * NS + a] = std::hypot(o.x, o.y) <= R;
            cellsInCircle += inCircle[b * NS + a];
        }
    // 방향 차이 alpha가 한 방향 구간에 기여하는 정도 (가우시안을 구간 폭만큼 적분)
    auto directionalContribution = [&](float alpha) {
        const float s = sD * std::sqrt(2.f);
        return 0.5f * (std::erf((alpha + dD / 2) / s) - std::erf((alpha - dD / 2) / s));
    };

    const std::vector<Minutia>& ms = minutiae;
    std::vector<int> neighbours;
    for (size_t i = 0; i < ms.size(); ++i) {
        const Minutia& mi = ms[i];
        neighbours.clear();
        for (size_t j = 0; j < ms.size(); ++j)
            if (j != i && std::hypot(ms[j].x - mi.x, ms[j].y - mi.y) <= R + reach) neighbours.push_back(static_cast<int>(j));
        if (static_cast<int>(neighbours.size()) < p.mccMinM) continue;

        std::vector<float> values(NS * NS * ND, 0.f);
        std::vector<uint8_t> valid(NS * NS, 0);
        int validCount = 0;
        const float c = std::cos(mi.theta), s = std::sin(mi.theta);
        std::vector<float> dTheta(neighbours.size());
        for (size_t q = 0; q < neighbours.size(); ++q) dTheta[q] = angleDiff(mi.theta, ms[neighbours[q]].theta);

        for (int cell = 0; cell < NS * NS; ++cell) {
            if (!inCircle[cell]) continue;
            const Point2 pc{mi.x + c * offsets[cell].x - s * offsets[cell].y, mi.y + s * offsets[cell].x + c * offsets[cell].y};
            if (p.mccValid != 1 && !isNearHull(hull, pc, p.mccOmega)) continue;
            if (p.mccValid >= 1 && !isForeground(pc.x, pc.y)) continue;
            valid[cell] = 1;
            ++validCount;
            float* vk = &values[cell * ND];
            for (size_t q = 0; q < neighbours.size(); ++q) {
                const Minutia& mt = ms[neighbours[q]];
                const float d = std::hypot(mt.x - pc.x, mt.y - pc.y);
                if (d > reach) continue;
                const float gs = spatialNorm * std::exp(-d * d / (2 * sS * sS));
                for (int k = 0; k < ND; ++k) {
                    const float phik = -kPi + (k + 0.5f) * dD;
                    vk[k] += gs * directionalContribution(angleDiff(phik, dTheta[q]));
                }
            }
            const float base = p.mccZeroBase ? sigmoid(0.f, p.mccMuPsi, p.mccTauPsi) : 0.f;
            for (int k = 0; k < ND; ++k) vk[k] = std::max(0.f, sigmoid(vk[k], p.mccMuPsi, p.mccTauPsi) - base);
        }
        if (validCount < p.mccMinVC * cellsInCircle) continue;  // 대부분 지문 밖이면 버린다
        cylinderMinutiae.push_back(mi);
        cylinders.push_back(std::move(values));
        cellValid.push_back(std::move(valid));
    }
}

}  // namespace fp

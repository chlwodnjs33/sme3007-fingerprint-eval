#include "Alignment.h"

#include <algorithm>
#include <cmath>

namespace fp {

// ================================================================== RigidTransform
RigidTransform RigidTransform::inverse() const {
    RigidTransform inv;
    inv.rot = -rot, inv.c = c, inv.s = -s;
    inv.tx = -(c * tx + s * ty);
    inv.ty = -(-s * tx + c * ty);
    return inv;
}

RigidTransform RigidTransform::fromPair(const Minutia& a, const Minutia& b) {
    RigidTransform r;
    r.rot = angleDiff(a.theta, b.theta);
    r.c = std::cos(r.rot), r.s = std::sin(r.rot);
    r.tx = a.x - (r.c * b.x - r.s * b.y);
    r.ty = a.y - (r.s * b.x + r.c * b.y);
    return r;
}

RigidTransform RigidTransform::fit(const std::vector<Point2>& a, const std::vector<Point2>& b) {
    const size_t n = a.size();
    Point2 ma{0, 0}, mb{0, 0};  // 무게중심
    for (size_t i = 0; i < n; ++i) ma.x += a[i].x, ma.y += a[i].y, mb.x += b[i].x, mb.y += b[i].y;
    ma.x /= n, ma.y /= n, mb.x /= n, mb.y /= n;
    double sxx = 0, sxy = 0;
    for (size_t i = 0; i < n; ++i) {
        const float ax = a[i].x - ma.x, ay = a[i].y - ma.y, bx = b[i].x - mb.x, by = b[i].y - mb.y;
        sxx += bx * ax + by * ay;
        sxy += bx * ay - by * ax;
    }
    RigidTransform r;
    r.rot = static_cast<float>(std::atan2(sxy, sxx));
    r.c = std::cos(r.rot), r.s = std::sin(r.rot);
    r.tx = ma.x - (r.c * mb.x - r.s * mb.y);
    r.ty = ma.y - (r.s * mb.x + r.c * mb.y);
    return r;
}

// ================================================================== ThinPlateSpline
// (Bazen & Gerez 2003 방식) 선형 연립방정식 [K+λI P; Pᵀ 0][w; a] = [v; 0] 을 가우스 소거법으로 푼다
bool ThinPlateSpline::fit(const std::vector<Point2>& src, const std::vector<Point2>& dst, double lambdaRel) {
    const int n = static_cast<int>(src.size()), N = n + 3;
    if (n < 3) return false;
    m_source = src;
    std::vector<double> L(static_cast<size_t>(N) * N, 0.0), bx(N, 0.0), by(N, 0.0);
    auto at = [&](int r, int c) -> double& { return L[static_cast<size_t>(r) * N + c]; };
    double meanK = 0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            const double dx = src[i].x - src[j].x, dy = src[i].y - src[j].y;
            const double k = kernel(dx * dx + dy * dy);
            at(i, j) = k;
            meanK += std::fabs(k);
        }
    meanK /= double(n) * n;
    for (int i = 0; i < n; ++i) {
        at(i, i) += lambdaRel * meanK;  // 정규화: 점을 정확히 지나지 않아도 되게
        const double row[3] = {1, src[i].x, src[i].y};
        for (int c = 0; c < 3; ++c) {
            at(i, n + c) = row[c];
            at(n + c, i) = row[c];
        }
        bx[i] = dst[i].x, by[i] = dst[i].y;
    }
    // 부분 피벗팅 가우스 소거 (오른쪽 항 두 개를 함께)
    for (int c = 0; c < N; ++c) {
        int pivot = c;
        for (int r = c + 1; r < N; ++r)
            if (std::fabs(at(r, c)) > std::fabs(at(pivot, c))) pivot = r;
        if (std::fabs(at(pivot, c)) < 1e-9) return false;
        if (pivot != c) {
            for (int k = 0; k < N; ++k) std::swap(at(c, k), at(pivot, k));
            std::swap(bx[c], bx[pivot]), std::swap(by[c], by[pivot]);
        }
        for (int r = c + 1; r < N; ++r) {
            const double f = at(r, c) / at(c, c);
            if (f == 0) continue;
            for (int k = c; k < N; ++k) at(r, k) -= f * at(c, k);
            bx[r] -= f * bx[c], by[r] -= f * by[c];
        }
    }
    // 뒤에서부터 대입
    std::vector<double> xx(N), yy(N);
    for (int r = N - 1; r >= 0; --r) {
        double sx = bx[r], sy = by[r];
        for (int k = r + 1; k < N; ++k) sx -= at(r, k) * xx[k], sy -= at(r, k) * yy[k];
        xx[r] = sx / at(r, r);
        yy[r] = sy / at(r, r);
    }
    m_wx.assign(xx.begin(), xx.begin() + n);
    m_wy.assign(yy.begin(), yy.begin() + n);
    for (int c = 0; c < 3; ++c) m_ax[c] = xx[n + c], m_ay[c] = yy[n + c];
    return true;
}

Point2 ThinPlateSpline::map(float x, float y) const {
    double fx = m_ax[0] + m_ax[1] * x + m_ax[2] * y, fy = m_ay[0] + m_ay[1] * x + m_ay[2] * y;
    for (size_t i = 0; i < m_source.size(); ++i) {
        const double dx = x - m_source[i].x, dy = y - m_source[i].y;
        const double u = kernel(dx * dx + dy * dy);
        fx += m_wx[i] * u, fy += m_wy[i] * u;
    }
    return {static_cast<float>(fx), static_cast<float>(fy)};
}

// ================================================================== RigidAlignmentMap
RigidAlignmentMap::RigidAlignmentMap(const RigidTransform& bToA)
    : m_aToB(bToA.inverse()), m_rotationDegrees(bToA.rot * 180.f / kPi) {}

Point2 RigidAlignmentMap::toB(float x, float y, float*) const { return m_aToB.apply(x, y); }

float RigidAlignmentMap::blockAngleDifference(int aDegrees, int bDegrees, float) const {
    return (aDegrees - (bDegrees + m_rotationDegrees)) * kPi / 180.f;
}

// ================================================================== ElasticAlignmentMap
Point2 ElasticAlignmentMap::toB(float x, float y, float* localRotation) const {
    const float gx = std::clamp(x / m_step, 0.f, m_gridW - 1.001f), gy = std::clamp(y / m_step, 0.f, m_gridH - 1.001f);
    const int i = static_cast<int>(gx), j = static_cast<int>(gy);
    const float fx = gx - i, fy = gy - j;
    auto P = [&](int a, int b) { return m_position[static_cast<size_t>(b) * m_gridW + a]; };
    auto R = [&](int a, int b) { return m_rotation[static_cast<size_t>(b) * m_gridW + a]; };
    const Point2 p00 = P(i, j), p10 = P(i + 1, j), p01 = P(i, j + 1), p11 = P(i + 1, j + 1);
    if (localRotation)
        *localRotation = (1 - fy) * ((1 - fx) * R(i, j) + fx * R(i + 1, j)) + fy * ((1 - fx) * R(i, j + 1) + fx * R(i + 1, j + 1));
    return {(1 - fy) * ((1 - fx) * p00.x + fx * p10.x) + fy * ((1 - fx) * p01.x + fx * p11.x),
            (1 - fy) * ((1 - fx) * p00.y + fx * p10.y) + fy * ((1 - fx) * p01.y + fx * p11.y)};
}

float ElasticAlignmentMap::blockAngleDifference(int aDegrees, int bDegrees, float localRotation) const {
    return (aDegrees - bDegrees) * kPi / 180.f + localRotation;  // B 방향을 그 위치의 회전량만큼 되돌린다
}

}  // namespace fp

#include "fp/Geometry.h"

#include <algorithm>

namespace fp {

std::vector<Point2> convexHull(std::vector<Point2> pts) {
    // Andrew의 단조 사슬 알고리즘: x로 정렬한 뒤 아래 사슬과 위 사슬을 만든다
    std::sort(pts.begin(), pts.end(), [](Point2 a, Point2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    if (pts.size() < 3) return pts;
    auto cross = [](Point2 o, Point2 a, Point2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
    std::vector<Point2> hull(2 * pts.size());
    size_t k = 0;
    for (size_t i = 0; i < pts.size(); ++i) {
        while (k >= 2 && cross(hull[k - 2], hull[k - 1], pts[i]) <= 0) --k;
        hull[k++] = pts[i];
    }
    for (size_t i = pts.size() - 1, t = k + 1; i-- > 0;) {
        while (k >= t && cross(hull[k - 2], hull[k - 1], pts[i]) <= 0) --k;
        hull[k++] = pts[i];
    }
    hull.resize(k - 1);
    return hull;
}

bool isNearHull(const std::vector<Point2>& h, Point2 p, float tolerance) {
    if (h.size() < 3) return false;
    bool inside = true;
    float best = 1e30f;  // 가장 가까운 변까지 거리의 제곱
    for (size_t i = 0; i < h.size(); ++i) {
        const Point2 a = h[i], b = h[(i + 1) % h.size()];
        const float ex = b.x - a.x, ey = b.y - a.y;
        if (ex * (p.y - a.y) - ey * (p.x - a.x) < 0) inside = false;  // 변의 오른쪽 = 바깥
        const float len2 = ex * ex + ey * ey;
        const float t = len2 > 0 ? std::clamp(((p.x - a.x) * ex + (p.y - a.y) * ey) / len2, 0.f, 1.f) : 0.f;
        const float dx = a.x + t * ex - p.x, dy = a.y + t * ey - p.y;
        best = std::min(best, dx * dx + dy * dy);
    }
    return inside || best <= tolerance * tolerance;
}

}  // namespace fp

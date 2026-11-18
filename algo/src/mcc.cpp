// Minutia Cylinder-Code matcher (Cappelli, Ferrara, Maltoni, IEEE TPAMI 2010)
// with Local Similarity Sort (LSS) and LSS with Relaxation (LSS-R).
#include <algorithm>
#include <cmath>
#include <numeric>

#include "fp/fpalgo.h"

namespace fp {

namespace {
constexpr float kPi = 3.14159265358979f;

float angDiff(float a, float b) {
    float d = std::fmod(a - b, 2 * kPi);
    if (d <= -kPi) d += 2 * kPi;
    if (d > kPi) d -= 2 * kPi;
    return d;
}
float sigmoidZ(float v, float mu, float tau) { return 1.f / (1.f + std::exp(-tau * (v - mu))); }

struct P2 { float x, y; };

std::vector<P2> convexHull(std::vector<P2> pts) {
    std::sort(pts.begin(), pts.end(), [](P2 a, P2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    if (pts.size() < 3) return pts;
    auto cross = [](P2 o, P2 a, P2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
    std::vector<P2> h(2 * pts.size());
    size_t k = 0;
    for (size_t i = 0; i < pts.size(); ++i) {
        while (k >= 2 && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
        h[k++] = pts[i];
    }
    for (size_t i = pts.size() - 1, t = k + 1; i-- > 0;) {
        while (k >= t && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
        h[k++] = pts[i];
    }
    h.resize(k - 1);
    return h;  // counter-clockwise
}

// true if p lies inside the hull or within `tol` of it
bool nearHull(const std::vector<P2>& h, P2 p, float tol) {
    if (h.size() < 3) return false;
    bool inside = true;
    float best = 1e30f;
    for (size_t i = 0; i < h.size(); ++i) {
        P2 a = h[i], b = h[(i + 1) % h.size()];
        float ex = b.x - a.x, ey = b.y - a.y;
        if (ex * (p.y - a.y) - ey * (p.x - a.x) < 0) inside = false;
        float len2 = ex * ex + ey * ey;
        float t = len2 > 0 ? std::clamp(((p.x - a.x) * ex + (p.y - a.y) * ey) / len2, 0.f, 1.f) : 0.f;
        float dx = a.x + t * ex - p.x, dy = a.y + t * ey - p.y;
        best = std::min(best, dx * dx + dy * dy);
    }
    return inside || best <= tol * tol;
}
}  // namespace

struct PreparedTemplate {
    std::vector<Minutia> m;               // minutiae with a valid cylinder
    std::vector<std::vector<float>> val;  // NS*NS*ND values per cylinder
    std::vector<std::vector<uint8_t>> ok; // NS*NS spatial validity per cylinder
    int cellsInCircle = 0;
    std::vector<Minutia> all;             // every minutia (for global pairing)
    std::vector<P2> hull;                 // convex hull of all minutiae
    int ofBlock = 0, ofW = 0, ofH = 0;    // orientation field (see Template)
    std::vector<uint8_t> ofDir, ofQual;
    int ofValid = 0;
    int rdScale = 0, rdW = 0, rdH = 0;    // downsampled enhanced ridge image (see Template)
    std::vector<uint8_t> ridge;
    int rdValid = 0;
};

namespace {
// Rigid transform mapping B coordinates into A's frame.
struct Rigid {
    float c = 1, s = 0, tx = 0, ty = 0, rot = 0;
    P2 apply(float x, float y) const { return {c * x - s * y + tx, s * x + c * y + ty}; }
};

Rigid fromPair(const Minutia& a, const Minutia& b) {
    Rigid r;
    r.rot = angDiff(a.theta, b.theta);
    r.c = std::cos(r.rot), r.s = std::sin(r.rot);
    r.tx = a.x - (r.c * b.x - r.s * b.y);
    r.ty = a.y - (r.s * b.x + r.c * b.y);
    return r;
}

// Least-squares rigid fit (2D Procrustes) of matched pairs b -> a.
Rigid fitRigid(const std::vector<P2>& a, const std::vector<P2>& b) {
    const size_t n = a.size();
    P2 ma{0, 0}, mb{0, 0};
    for (size_t i = 0; i < n; ++i) ma.x += a[i].x, ma.y += a[i].y, mb.x += b[i].x, mb.y += b[i].y;
    ma.x /= n, ma.y /= n, mb.x /= n, mb.y /= n;
    double sxx = 0, sxy = 0;
    for (size_t i = 0; i < n; ++i) {
        float ax = a[i].x - ma.x, ay = a[i].y - ma.y, bx = b[i].x - mb.x, by = b[i].y - mb.y;
        sxx += bx * ax + by * ay;
        sxy += bx * ay - by * ax;
    }
    Rigid r;
    r.rot = static_cast<float>(std::atan2(sxy, sxx));
    r.c = std::cos(r.rot), r.s = std::sin(r.rot);
    r.tx = ma.x - (r.c * mb.x - r.s * mb.y);
    r.ty = ma.y - (r.s * mb.x + r.c * mb.y);
    return r;
}

struct PairResult { int n = 0; std::vector<P2> pa, pb; };

// Greedy one-to-one minutiae pairing under transform T, with tolerance growing away from the anchor.
PairResult pairUnder(const std::vector<Minutia>& A, const std::vector<Minutia>& B, const Rigid& T, P2 anchor,
                     const Params& p) {
    struct Cand { float d; int i, j; };
    std::vector<Cand> cs;
    std::vector<P2> tb(B.size());
    for (size_t j = 0; j < B.size(); ++j) tb[j] = T.apply(B[j].x, B[j].y);
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < B.size(); ++j) {
            float dx = A[i].x - tb[j].x, dy = A[i].y - tb[j].y;
            float d = std::sqrt(dx * dx + dy * dy);
            float r = std::hypot(A[i].x - anchor.x, A[i].y - anchor.y);
            if (d > p.mccPairDist + p.mccPairDistK * r) continue;
            if (std::fabs(angDiff(A[i].theta, B[j].theta + T.rot)) > p.mccPairAngle) continue;
            cs.push_back({d, static_cast<int>(i), static_cast<int>(j)});
        }
    std::sort(cs.begin(), cs.end(), [](const Cand& a, const Cand& b) { return a.d < b.d; });
    std::vector<char> ua(A.size(), 0), ub(B.size(), 0);
    PairResult res;
    for (const auto& c : cs) {
        if (ua[c.i] || ub[c.j]) continue;
        ua[c.i] = ub[c.j] = 1;
        ++res.n;
        res.pa.push_back({A[c.i].x, A[c.i].y});
        res.pb.push_back({B[c.j].x, B[c.j].y});
    }
    return res;
}

// Global pairing score: best over seed pairs of n^2 / (overlapA * overlapB).
double pairingScore(const PreparedTemplate& A, const PreparedTemplate& B,
                    const std::vector<std::pair<int, int>>& seeds, const Params& p, Rigid* bestT,
                    std::vector<std::pair<Rigid, double>>* all = nullptr) {
    double best = -1;
    const float tol = p.mccPairDist;
    for (const auto& sd : seeds) {
        const Minutia &ma = A.m[sd.first], &mb = B.m[sd.second];
        Rigid T = fromPair(ma, mb);
        P2 anchor{ma.x, ma.y};
        PairResult pr = pairUnder(A.all, B.all, T, anchor, p);
        if (pr.n >= 3) {  // refine the alignment on the matched pairs and pair again
            T = fitRigid(pr.pa, pr.pb);
            pr = pairUnder(A.all, B.all, T, anchor, p);
        }
        // overlap: minutiae of each template lying inside the other's (transformed) hull
        std::vector<P2> hb(B.hull.size());
        for (size_t k = 0; k < hb.size(); ++k) hb[k] = T.apply(B.hull[k].x, B.hull[k].y);
        Rigid inv;
        inv.rot = -T.rot, inv.c = T.c, inv.s = -T.s;
        inv.tx = -(T.c * T.tx + T.s * T.ty);
        inv.ty = -(-T.s * T.tx + T.c * T.ty);
        std::vector<P2> ha(A.hull.size());
        for (size_t k = 0; k < ha.size(); ++k) ha[k] = inv.apply(A.hull[k].x, A.hull[k].y);
        int oa = 0, ob = 0;
        for (const auto& m : A.all) oa += nearHull(hb, {m.x, m.y}, tol);
        for (const auto& m : B.all) ob += nearHull(ha, {m.x, m.y}, tol);
        float k0 = p.mccPairMinOverlap;
        double s = double(pr.n) * pr.n / (std::max<float>(oa, k0) * std::max<float>(ob, k0));
        if (all) all->push_back({T, std::min(1.0, s)});
        if (s > best) {
            best = s;
            if (bestT) *bestT = T;
        }
    }
    return std::clamp(best, 0.0, 1.0);
}

// Orientation-field agreement of A and B (B mapped into A's frame by T), in [0,1].
double orientationScore(const PreparedTemplate& A, const PreparedTemplate& B, const Rigid& T, const Params& p) {
    if (A.ofValid == 0 || B.ofValid == 0) return 0;
    const float rotDeg = T.rot * 180.f / kPi;
    // inverse transform: A frame -> B frame
    const float c = T.c, s = -T.s;
    const float tx = -(T.c * T.tx + T.s * T.ty), ty = -(-T.s * T.tx + T.c * T.ty);
    double sw = 0, sa = 0;
    int overlap = 0;
    for (int by = 0; by < A.ofH; ++by)
        for (int bx = 0; bx < A.ofW; ++bx) {
            const size_t ka = static_cast<size_t>(by) * A.ofW + bx;
            if (A.ofDir[ka] == 255) continue;
            float x = (bx + 0.5f) * A.ofBlock, y = (by + 0.5f) * A.ofBlock;
            float xb = c * x - s * y + tx, yb = s * x + c * y + ty;
            int ix = static_cast<int>(std::floor(xb / B.ofBlock)), iy = static_cast<int>(std::floor(yb / B.ofBlock));
            if (ix < 0 || iy < 0 || ix >= B.ofW || iy >= B.ofH) continue;
            const size_t kb = static_cast<size_t>(iy) * B.ofW + ix;
            if (B.ofDir[kb] == 255) continue;
            ++overlap;
            float d = (A.ofDir[ka] - (B.ofDir[kb] + rotDeg)) * kPi / 180.f;
            float w = (A.ofQual[ka] / 255.f) * (B.ofQual[kb] / 255.f) + 1e-3f;
            sw += w;
            sa += w * std::cos(2 * d);
        }
    if (overlap == 0 || sw <= 0) return 0;
    double agree = std::max(0.0, sa / sw);
    double frac = double(overlap) / std::min(A.ofValid, B.ofValid);
    return agree * std::min(1.0, frac / std::max(1e-3f, p.ofMinOverlap));
}

// Ridge-pattern correlation: warp B's enhanced ridge image into A's frame, then per block take the best
// normalized cross-correlation over small shifts (tolerates distortion). Returns [0,1].
double ridgeScore(const PreparedTemplate& A, const PreparedTemplate& B, const Rigid& T, const Params& p) {
    if (A.rdValid == 0 || B.rdValid == 0 || A.rdScale <= 0 || B.rdScale <= 0) return 0;
    const int W = A.rdW, H = A.rdH;
    const float sa = static_cast<float>(A.rdScale), sb = static_cast<float>(B.rdScale);
    // inverse transform: A frame -> B frame
    const float c = T.c, s = -T.s;
    const float tx = -(T.c * T.tx + T.s * T.ty), ty = -(-T.s * T.tx + T.c * T.ty);
    std::vector<float> wb(static_cast<size_t>(W) * H, 0.f);
    std::vector<uint8_t> vb(wb.size(), 0);
    for (int v = 0; v < H; ++v)
        for (int u = 0; u < W; ++u) {
            const size_t k = static_cast<size_t>(v) * W + u;
            float x = (u + 0.5f) * sa, y = (v + 0.5f) * sa;
            float xb = (c * x - s * y + tx) / sb - 0.5f, yb = (s * x + c * y + ty) / sb - 0.5f;
            int x0 = static_cast<int>(std::floor(xb)), y0 = static_cast<int>(std::floor(yb));
            if (x0 < 0 || y0 < 0 || x0 + 1 >= B.rdW || y0 + 1 >= B.rdH) continue;
            const uint8_t* r0 = &B.ridge[static_cast<size_t>(y0) * B.rdW + x0];
            const uint8_t* r1 = r0 + B.rdW;
            if (!r0[0] || !r0[1] || !r1[0] || !r1[1]) continue;
            float fx = xb - x0, fy = yb - y0;
            float val = (1 - fy) * ((1 - fx) * r0[0] + fx * r0[1]) + fy * ((1 - fx) * r1[0] + fx * r1[1]);
            wb[k] = val - 128.f;
            vb[k] = 1;
        }
    const int Bk = std::max(4, p.rdBlock), S = std::max(0, p.rdShift);
    double sumW = 0, sumC = 0;
    int overlap = 0, blocksA = 0;
    for (int by = 0; by + Bk <= H; by += Bk)
        for (int bx = 0; bx + Bk <= W; bx += Bk) {
            int nA = 0;
            for (int v = by; v < by + Bk; ++v)
                for (int u = bx; u < bx + Bk; ++u) nA += A.ridge[static_cast<size_t>(v) * W + u] != 0;
            if (nA * 4 < Bk * Bk * 3) continue;
            ++blocksA;
            double best = -2;
            int bestN = 0;
            for (int dy = -S; dy <= S; ++dy)
                for (int dx = -S; dx <= S; ++dx) {
                    double sa1 = 0, sb1 = 0, saa = 0, sbb = 0, sab = 0;
                    int n = 0;
                    for (int v = by; v < by + Bk; ++v) {
                        int vv = v + dy;
                        if (vv < 0 || vv >= H) continue;
                        for (int u = bx; u < bx + Bk; ++u) {
                            int uu = u + dx;
                            if (uu < 0 || uu >= W) continue;
                            const size_t ka = static_cast<size_t>(v) * W + u, kb = static_cast<size_t>(vv) * W + uu;
                            if (!A.ridge[ka] || !vb[kb]) continue;
                            float a = A.ridge[ka] - 128.f, b = wb[kb];
                            sa1 += a, sb1 += b, saa += a * a, sbb += b * b, sab += a * b;
                            ++n;
                        }
                    }
                    if (n * 2 < Bk * Bk) continue;
                    double cov = sab - sa1 * sb1 / n;
                    double va = saa - sa1 * sa1 / n, vbv = sbb - sb1 * sb1 / n;
                    if (va <= 1e-6 || vbv <= 1e-6) continue;
                    double r = cov / std::sqrt(va * vbv);
                    if (r > best) best = r, bestN = n;
                }
            if (best < -1) continue;
            ++overlap;
            sumW += bestN;
            sumC += bestN * best;
        }
    if (overlap == 0 || sumW <= 0) return 0;
    double corr = std::max(0.0, sumC / sumW);
    const double blocksB = double(B.rdValid) * (sb * sb) / (sa * sa) / (Bk * Bk);
    double frac = overlap / std::max(1.0, std::min<double>(blocksA, blocksB));
    return corr * std::min(1.0, frac / std::max(1e-3f, p.ofMinOverlap));
}

double relaxScore(const PreparedTemplate& A, const PreparedTemplate& B, const std::vector<std::pair<int, int>>& pr,
                  const std::vector<float>& l0, int nP, const Params& p);
}  // namespace

void PreparedDeleter::operator()(PreparedTemplate* p) const { delete p; }

PreparedPtr prepare(const Template& t, const Params& p) {
    PreparedPtr out(new PreparedTemplate);
    const int NS = p.mccNS, ND = p.mccND;
    const float R = p.mccR, sS = p.mccSigmaS, sD = p.mccSigmaD;
    const float dS = 2 * R / NS, dD = 2 * kPi / ND;
    const float gsNorm = 1.f / (sS * std::sqrt(2 * kPi));
    const float reach = 3 * sS;

    std::vector<P2> pts;
    for (const auto& m : t.minutiae) pts.push_back({m.x, m.y});
    std::vector<P2> hull = convexHull(pts);
    out->all = t.minutiae;
    out->hull = hull;
    out->ofBlock = t.ofBlock, out->ofW = t.ofW, out->ofH = t.ofH;
    out->ofDir = t.ofDir, out->ofQual = t.ofQual;
    for (uint8_t d : t.ofDir) out->ofValid += d != 255;
    out->rdScale = t.rdScale, out->rdW = t.rdW, out->rdH = t.rdH;
    out->ridge = t.ridge;
    for (uint8_t v : t.ridge) out->rdValid += v != 0;

    // cell offsets in the cylinder's local frame
    std::vector<P2> off(NS * NS);
    std::vector<uint8_t> inCircle(NS * NS);
    for (int a = 0; a < NS; ++a)
        for (int b = 0; b < NS; ++b) {
            P2 o{dS * (a - (NS - 1) / 2.f), dS * (b - (NS - 1) / 2.f)};
            off[b * NS + a] = o;
            inCircle[b * NS + a] = std::hypot(o.x, o.y) <= R;
            out->cellsInCircle += inCircle[b * NS + a];
        }
    auto GD = [&](float alpha) {
        float s = sD * std::sqrt(2.f);
        return 0.5f * (std::erf((alpha + dD / 2) / s) - std::erf((alpha - dD / 2) / s));
    };

    const auto& ms = t.minutiae;
    std::vector<int> nb;
    for (size_t i = 0; i < ms.size(); ++i) {
        const Minutia& mi = ms[i];
        nb.clear();
        for (size_t j = 0; j < ms.size(); ++j)
            if (j != i && std::hypot(ms[j].x - mi.x, ms[j].y - mi.y) <= R + reach) nb.push_back(static_cast<int>(j));
        if (static_cast<int>(nb.size()) < p.mccMinM) continue;

        std::vector<float> v(NS * NS * ND, 0.f);
        std::vector<uint8_t> ok(NS * NS, 0);
        int valid = 0;
        float c = std::cos(mi.theta), s = std::sin(mi.theta);
        std::vector<float> dth(nb.size());
        for (size_t q = 0; q < nb.size(); ++q) dth[q] = angDiff(mi.theta, ms[nb[q]].theta);

        for (int cell = 0; cell < NS * NS; ++cell) {
            if (!inCircle[cell]) continue;
            P2 pc{mi.x + c * off[cell].x - s * off[cell].y, mi.y + s * off[cell].x + c * off[cell].y};
            if (!nearHull(hull, pc, p.mccOmega)) continue;
            ok[cell] = 1;
            ++valid;
            float* vk = &v[cell * ND];
            for (size_t q = 0; q < nb.size(); ++q) {
                const Minutia& mt = ms[nb[q]];
                float d = std::hypot(mt.x - pc.x, mt.y - pc.y);
                if (d > reach) continue;
                float gs = gsNorm * std::exp(-d * d / (2 * sS * sS));
                for (int k = 0; k < ND; ++k) {
                    float phik = -kPi + (k + 0.5f) * dD;
                    vk[k] += gs * GD(angDiff(phik, dth[q]));
                }
            }
            const float base = p.mccZeroBase ? sigmoidZ(0.f, p.mccMuPsi, p.mccTauPsi) : 0.f;
            for (int k = 0; k < ND; ++k)
                vk[k] = std::max(0.f, sigmoidZ(vk[k], p.mccMuPsi, p.mccTauPsi) - base);
        }
        if (valid < p.mccMinVC * out->cellsInCircle) continue;
        out->m.push_back(mi);
        out->val.push_back(std::move(v));
        out->ok.push_back(std::move(ok));
    }
    return out;
}

namespace {
double matchOneWay(const PreparedTemplate& A, const PreparedTemplate& B, const Params& p);
}

double match(const PreparedTemplate& A, const PreparedTemplate& B, const Params& p) {
    double ab = matchOneWay(A, B, p);
    if (!p.symmetric) return ab;
    return 0.5 * (ab + matchOneWay(B, A, p));
}

namespace {
double matchOneWay(const PreparedTemplate& A, const PreparedTemplate& B, const Params& p) {
    const int nA = static_cast<int>(A.m.size()), nB = static_cast<int>(B.m.size());
    if (nA == 0 || nB == 0) return 0.0;
    const int NS = p.mccNS, ND = p.mccND;
    const int minCells = static_cast<int>(std::ceil(p.mccMinME * A.cellsInCircle));

    std::vector<float> G(static_cast<size_t>(nA) * nB, 0.f);
    for (int i = 0; i < nA; ++i)
        for (int j = 0; j < nB; ++j) {
            if (std::fabs(angDiff(A.m[i].theta, B.m[j].theta)) > p.mccDeltaTheta) continue;
            const auto &va = A.val[i], &vb = B.val[j];
            const auto &oa = A.ok[i], &ob = B.ok[j];
            int cells = 0;
            float na = 0, nb = 0, dd = 0;
            for (int cell = 0; cell < NS * NS; ++cell) {
                if (!(oa[cell] && ob[cell])) continue;
                ++cells;
                for (int k = 0; k < ND; ++k) {
                    float x = va[cell * ND + k], y = vb[cell * ND + k];
                    na += x * x, nb += y * y, dd += (x - y) * (x - y);
                }
            }
            if (cells < minCells) continue;
            float den = std::sqrt(na) + std::sqrt(nb);
            if (den > 0) G[(size_t)i * nB + j] = 1.f - std::sqrt(dd) / den;
        }

    const int nmin = std::min(nA, nB);
    const int nP = p.mccMinNP +
                   static_cast<int>(std::lround(sigmoidZ(float(nmin), p.mccMuP, p.mccTauP) * (p.mccMaxNP - p.mccMinNP)));

    // greedy one-to-one top pairs (LSS-R candidates and pairing seeds)
    std::vector<int> order(G.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return G[a] > G[b]; });
    std::vector<char> usedA(nA, 0), usedB(nB, 0);
    std::vector<std::pair<int, int>> pr;
    std::vector<float> l0;
    for (int idx : order) {
        if (G[idx] <= 0 || static_cast<int>(pr.size()) >= nmin) break;
        int i = idx / nB, j = idx % nB;
        if (usedA[i] || usedB[j]) continue;
        usedA[i] = usedB[j] = 1;
        pr.push_back({i, j});
        l0.push_back(G[idx]);
    }
    const int nR = static_cast<int>(pr.size());
    if (nR == 0) return 0.0;

    double local = 0;
    if (p.mccRelax <= 0) {  // LSS
        std::vector<float> s = G;
        int take = std::min<int>(nP, static_cast<int>(s.size()));
        std::partial_sort(s.begin(), s.begin() + take, s.end(), std::greater<float>());
        local = std::clamp(std::accumulate(s.begin(), s.begin() + take, 0.0) / nP, 0.0, 1.0);
    } else {
        local = relaxScore(A, B, pr, l0, nP, p);
    }
    if (p.scoreMode == 1) return local;
    double pair = 0, of = 0, rd = 0;
    const bool needPair = p.mccPairW > 0 || p.ofW > 0 || p.rdW > 0 || p.scoreMode >= 2;
    if (needPair) {
        std::vector<std::pair<int, int>> seeds(pr.begin(), pr.begin() + std::min(nR, p.mccPairSeeds));
        Rigid T;
        std::vector<std::pair<Rigid, double>> cands;
        pair = pairingScore(A, B, seeds, p, &T, p.alignJoint ? &cands : nullptr);
        if (p.scoreMode == 2) return pair;
        if (p.alignJoint && p.ofW > 0) {
            // choose the alignment maximizing the combined pairing + orientation evidence
            double best = -1;
            for (const auto& c : cands) {
                double o = orientationScore(A, B, c.first, p);
                double v = p.mccPairW * c.second + p.ofW * o;
                if (v > best) best = v, pair = c.second, of = o, T = c.first;
            }
        } else if (p.ofW > 0 || p.scoreMode == 3) {
            of = orientationScore(A, B, T, p);
        }
        if (p.scoreMode == 3) return of;
        if (p.rdW > 0 || p.scoreMode == 4) rd = ridgeScore(A, B, T, p);
        if (p.scoreMode == 4) return rd;
    }
    double s = (1 - p.mccPairW - p.ofW - p.rdW) * p.mccLocalScale * local + p.mccPairW * pair + p.ofW * of +
               p.rdW * rd;
    // Monotonic rescale: spreads the decision region over [0,1] so 3-decimal rounding keeps resolution.
    if (p.scoreTau > 0) s = 1.0 - std::exp(-std::max(0.0, s) / p.scoreTau);
    return std::clamp(s, 0.0, 1.0);
}
}  // namespace

namespace {
// LSS-R relaxation on geometric compatibility of the candidate pairs.
double relaxScore(const PreparedTemplate& A, const PreparedTemplate& B, const std::vector<std::pair<int, int>>& pr,
                  const std::vector<float>& l0, int nP, const Params& p) {
    const int nR = static_cast<int>(pr.size());

    auto dR = [](const Minutia& m1, const Minutia& m2) {
        return angDiff(m1.theta, std::atan2(m2.y - m1.y, m2.x - m1.x));
    };
    std::vector<float> rho(static_cast<size_t>(nR) * nR, 0.f);
    for (int t = 0; t < nR; ++t)
        for (int k = 0; k < nR; ++k) {
            if (t == k) continue;
            const Minutia &at = A.m[pr[t].first], &ak = A.m[pr[k].first];
            const Minutia &bt = B.m[pr[t].second], &bk = B.m[pr[k].second];
            float d1 = std::fabs(std::hypot(at.x - ak.x, at.y - ak.y) - std::hypot(bt.x - bk.x, bt.y - bk.y));
            float d2 = std::fabs(angDiff(angDiff(at.theta, ak.theta), angDiff(bt.theta, bk.theta)));
            float d3 = std::fabs(angDiff(dR(at, ak), dR(bt, bk)));
            rho[(size_t)t * nR + k] = sigmoidZ(d1, p.mccRho1Mu, p.mccRho1Tau) *
                                      sigmoidZ(d2, p.mccRho2Mu, p.mccRhoTau) * sigmoidZ(d3, p.mccRho2Mu, p.mccRhoTau);
        }
    std::vector<float> lam = l0, nxt(nR);
    for (int it = 0; it < p.mccRelax; ++it) {
        for (int t = 0; t < nR; ++t) {
            float s = 0;
            for (int k = 0; k < nR; ++k) s += rho[(size_t)t * nR + k] * lam[k];
            nxt[t] = p.mccWR * lam[t] + (1 - p.mccWR) * (nR > 1 ? s / (nR - 1) : 0.f);
        }
        lam.swap(nxt);
    }
    std::vector<int> idx(nR);
    std::iota(idx.begin(), idx.end(), 0);
    std::sort(idx.begin(), idx.end(), [&](int a, int b) { return lam[a] / l0[a] > lam[b] / l0[b]; });
    int take = std::min(nP, nR);
    double sum = 0;
    for (int q = 0; q < take; ++q) sum += lam[idx[q]];
    return std::clamp(sum / nP, 0.0, 1.0);
}
}  // namespace

}  // namespace fp

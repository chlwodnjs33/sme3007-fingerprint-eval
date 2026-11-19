// fpcheck: invariance sanity tests for the matcher.
//   self    : image vs itself                -> should be ~1
//   rot/shift: image vs rotated+shifted copy -> should stay high
//   minutia-level: template vs exactly transformed template (no re-extraction)
// usage: fpcheck <image.tif> [--set name=value]...
#include <cmath>
#include <cstdio>
#include <string>

#include "fp/FeatureExtractor.h"
#include "fp/Matcher.h"
#include "fp/PreparedTemplate.h"
#include "tiff.h"

static GrayImage transformImage(const GrayImage& s, float deg, float tx, float ty) {
    GrayImage d = s;
    float a = deg * 3.14159265f / 180.f, c = std::cos(a), sn = std::sin(a);
    float cx = s.width / 2.f, cy = s.height / 2.f;
    for (int y = 0; y < s.height; ++y)
        for (int x = 0; x < s.width; ++x) {
            // inverse map: dst -> src
            float X = x - cx - tx, Y = y - cy - ty;
            float sx = c * X + sn * Y + cx, sy = -sn * X + c * Y + cy;
            int ix = static_cast<int>(std::lround(sx)), iy = static_cast<int>(std::lround(sy));
            d.pixels[static_cast<size_t>(y) * s.width + x] =
                (ix >= 0 && iy >= 0 && ix < s.width && iy < s.height) ? s.pixels[static_cast<size_t>(iy) * s.width + ix] : 255;
        }
    return d;
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    fp::Params prm = fp::ParamTable::defaults();
    for (int i = 2; i + 1 < argc; i += 2) {
        std::string v = argv[i + 1];
        auto eq = v.find('=');
        fp::ParamTable::set(prm, v.substr(0, eq), std::stod(v.substr(eq + 1)));
    }
    GrayImage img;
    if (!readTiff(argv[1], img)) return 1;
    const fp::FeatureExtractor extractor(prm);
    const fp::Matcher matcher(prm);
    const fp::FingerprintTemplate t0 = extractor.extract(img.pixels.data(), img.width, img.height);
    const fp::PreparedTemplate p0(t0, prm);
    std::printf("minutiae=%zu  self=%.4f\n", t0.minutiae.size(), matcher.compare(p0, p0));

    for (float deg : {0.f, 10.f, 25.f, -25.f, 45.f}) {
        // exact minutia-level transform (tests matcher invariance only)
        fp::FingerprintTemplate tm = t0;
        float a = deg * 3.14159265f / 180.f, c = std::cos(a), s = std::sin(a);
        for (auto& m : tm.minutiae) {
            float x = m.x - 200, y = m.y - 200;
            m.x = c * x - s * y + 230, m.y = s * x + c * y + 190;
            m.theta = std::fmod(m.theta + a + 6.2831853f, 6.2831853f);
        }
        const fp::PreparedTemplate pm(tm, prm);
        // image-level transform (tests extraction repeatability too)
        GrayImage r = transformImage(img, deg, 15, -10);
        const fp::FingerprintTemplate tr = extractor.extract(r.pixels.data(), r.width, r.height);
        const fp::PreparedTemplate pr(tr, prm);
        // repeatability: map original minutiae into rotated image, find counterparts
        int posHit = 0, dirHit = 0, flip = 0;
        float cx = img.width / 2.f, cy = img.height / 2.f;
        for (const auto& m : t0.minutiae) {
            float X = m.x - cx, Y = m.y - cy;
            float ex = c * X - s * Y + cx + 15, ey = s * X + c * Y + cy - 10;
            float et = m.theta + a;
            const fp::Minutia* best = nullptr;
            float bd = 64;
            for (const auto& q : tr.minutiae) {
                float d = (q.x - ex) * (q.x - ex) + (q.y - ey) * (q.y - ey);
                if (d < bd) bd = d, best = &q;
            }
            if (!best) continue;
            ++posHit;
            float dd = std::fabs(std::remainder(best->theta - et, 6.2831853f));
            if (dd < 0.52f) ++dirHit;
            else if (dd > 2.6f) ++flip;
        }
        std::printf("rot %+5.1f deg: minutia-level=%.4f  image-level=%.4f (minutiae %zu) | pos %d/%zu dirOK %d flip %d\n",
                    deg, matcher.compare(p0, pm), matcher.compare(p0, pr), tr.minutiae.size(), posHit,
                    t0.minutiae.size(), dirHit, flip);
    }
    return 0;
}

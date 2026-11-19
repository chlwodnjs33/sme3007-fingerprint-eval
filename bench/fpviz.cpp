// fpviz: renders extraction stages of one image to a PNG for visual debugging.
//   panel 1: original + segmentation (background tinted) + minutiae
//   panel 2: Gabor-enhanced image
//   panel 3: binary ridges (gray) + skeleton (white) + minutiae
// Minutiae: red = ending, green = bifurcation, line = direction; yellow dot = removed by filter.
// usage: fpviz <image.tif> <out.png> [--set name=value]...
#include <cmath>
#include <cstdio>
#include <string>

#include "fp/FeatureExtractor.h"
#include "png.h"
#include "tiff.h"

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: fpviz <image.tif> <out.png> [--set name=value]...\n");
        return 2;
    }
    fp::Params prm = fp::ParamTable::defaults();
    for (int i = 3; i + 1 < argc; i += 2) {
        std::string v = argv[i + 1];
        auto eq = v.find('=');
        if (std::string(argv[i]) != "--set" || eq == std::string::npos ||
            !fp::ParamTable::set(prm, v.substr(0, eq), std::stod(v.substr(eq + 1)))) {
            std::fprintf(stderr, "bad option %s %s\n", argv[i], argv[i + 1]);
            return 2;
        }
    }
    GrayImage img;
    std::string err;
    if (!readTiff(argv[1], img, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    fp::ExtractStats st;
    fp::ExtractDebug dbg;
    const fp::FingerprintTemplate t = fp::FeatureExtractor(prm).extract(img.pixels.data(), img.width, img.height, &st, &dbg);

    const int w = img.width, h = img.height, W = 3 * w;
    std::vector<uint8_t> rgb(static_cast<size_t>(W) * h * 3);
    auto put = [&](int px, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        size_t o = (static_cast<size_t>(y) * W + px * w + x) * 3;
        rgb[o] = r, rgb[o + 1] = g, rgb[o + 2] = b;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            size_t i = static_cast<size_t>(y) * w + x;
            uint8_t g = img.pixels[i];
            if (dbg.mask[i]) put(0, x, y, g, g, g);
            else put(0, x, y, g / 2, g / 2, static_cast<uint8_t>(g / 2 + 100));
            uint8_t e = dbg.enhanced[i];
            put(1, x, y, e, e, e);
            uint8_t s = dbg.skeleton[i] ? 255 : (dbg.binary[i] ? 90 : 0);
            put(2, x, y, s, s, s);
        }
    auto marker = [&](int panel, const fp::Minutia& m, bool removed) {
        uint8_t r = 255, g = 0, b = 0;
        if (removed) r = 255, g = 220, b = 0;
        else if (m.type == fp::kBifurcation) r = 0, g = 230, b = 0;
        int R = removed ? 1 : 3;
        for (int dy = -R; dy <= R; ++dy)
            for (int dx = -R; dx <= R; ++dx)
                if (removed || std::abs(dx) == R || std::abs(dy) == R) put(panel, int(m.x) + dx, int(m.y) + dy, r, g, b);
        if (!removed)
            for (int k = 0; k < 12; ++k)
                put(panel, int(m.x + k * std::cos(m.theta)), int(m.y + k * std::sin(m.theta)), r, g, b);
    };
    for (int panel : {0, 2}) {
        for (const auto& m : dbg.rawMinutiae) marker(panel, m, true);
        for (const auto& m : t.minutiae) marker(panel, m, false);
    }
    if (!writePngRgb(argv[2], W, h, rgb)) {
        std::fprintf(stderr, "cannot write %s\n", argv[2]);
        return 1;
    }
    std::printf("%s: %dx%d lambda=%.2f fg=%d%% raw=%d final=%zu\n", argv[1], w, h, st.wavelength, st.foregroundPct,
                st.rawMinutiae, t.minutiae.size());
    return 0;
}

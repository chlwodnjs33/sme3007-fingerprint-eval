// dllcheck: load a KISA fingerprint DLL with LoadLibrary and call it exactly like a test tool would.
// Built for the same bitness as the DLL (use the Win32 build for 32-bit DLLs).
//   dllcheck <FpAlgo.dll> [dataDir]
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "tiff.h"

using ExtractFn = int (*)(int, unsigned char*, unsigned char*, int*, int*, char*);
using CompareFn = int (*)(unsigned char*, unsigned char*, double*, int*, char*);

namespace {
ExtractFn gEnroll, gAttempt;
CompareFn gCompare;

struct Result { int ret = 0, size = 0, code = 0; std::string msg; std::vector<unsigned char> tpl; };

Result extract(ExtractFn fn, int iType, const std::string& path) {
    Result r;
    GrayImage img;
    std::string err;
    if (!readTiff(path, img, &err)) { r.msg = "readTiff: " + err; return r; }
    r.tpl.assign(1000000, 0);
    char msg[256] = {};
    r.ret = fn(iType, img.pixels.data(), r.tpl.data(), &r.size, &r.code, msg);
    r.msg = msg;
    return r;
}

double compare(Result& a, Result& b, int* ret) {
    double s = -1;
    int code = 0;
    char msg[256] = {};
    *ret = gCompare(a.tpl.data(), b.tpl.data(), &s, &code, msg);
    return s;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: dllcheck <dll> [dataDir]\n"); return 2; }
    std::string data = argc > 2 ? argv[2] : "data";
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { std::fprintf(stderr, "LoadLibrary failed (error %lu)\n", GetLastError()); return 1; }
    gEnroll = reinterpret_cast<ExtractFn>(GetProcAddress(h, "KISA_Enroll"));
    gAttempt = reinterpret_cast<ExtractFn>(GetProcAddress(h, "KISA_Attempt"));
    gCompare = reinterpret_cast<CompareFn>(GetProcAddress(h, "KISA_Compare"));
    if (!gEnroll || !gAttempt || !gCompare) { std::fprintf(stderr, "missing KISA exports\n"); return 1; }
    std::printf("loaded %s (%d-bit process)\n", argv[1], static_cast<int>(sizeof(void*) * 8));

    int failures = 0;
    const struct { const char* db; int iType; } dbs[] = {
        {"FVC2000_DB3_B", 1}, {"FVC2002_DB3_B", 2}, {"FVC2004_DB1_B", 3}};
    for (const auto& d : dbs) {
        std::string dir = data + "/" + d.db + "/";
        Result e = extract(gEnroll, d.iType, dir + "101_1.tif");
        Result g = extract(gAttempt, d.iType, dir + "101_2.tif");
        Result i = extract(gAttempt, d.iType, dir + "102_1.tif");
        int rg = 0, ri = 0;
        double gen = compare(e, g, &rg), imp = compare(e, i, &ri);
        bool ok = e.ret == 1 && g.ret == 1 && i.ret == 1 && rg == 1 && ri == 1 && gen > imp &&
                  gen >= 0 && gen <= 1 && imp >= 0 && imp <= 1;
        failures += !ok;
        std::printf("%-14s ret=%d%d%d/%d%d tpl=%d/%dB genuine=%.3f impostor=%.3f %s\n", d.db, e.ret, g.ret,
                    i.ret, rg, ri, e.size, g.size, gen, imp, ok ? "OK" : "FAIL");
    }
    // Robustness: synthetic degenerate images for every supported iType must not crash, and must either
    // fail cleanly (ret 0) or produce a template that compares to a score in [0,1].
    const struct { int iType, w, h; } types[] = {{1, 448, 478}, {2, 300, 300}, {3, 640, 480},
                                                 {5, 280, 320}, {7, 292, 525}, {8, 248, 292}, {9, 288, 320}};
    std::vector<std::vector<unsigned char>> tpls;
    for (const auto& t : types) {
        const char* names[] = {"white", "black", "noise", "stripes"};
        for (int kind = 0; kind < 4; ++kind) {
            std::vector<unsigned char> img(static_cast<size_t>(t.w) * t.h);
            unsigned rnd = 12345;
            for (size_t i = 0; i < img.size(); ++i) {
                rnd = rnd * 1103515245u + 12345u;
                int x = static_cast<int>(i % t.w);
                img[i] = kind == 0 ? 255 : kind == 1 ? 0 : kind == 2 ? (rnd >> 16) & 0xff
                                                                   : (x / 4) % 2 ? 40 : 210;
            }
            std::vector<unsigned char> tpl(1000000, 0);
            int size = 0, code = 0;
            char msg[256] = {};
            int ret = gEnroll(t.iType, img.data(), tpl.data(), &size, &code, msg);
            bool ok = ret == 0 || (ret == 1 && size > 0 && size < 1000000);
            if (ret == 1) {
                int rc = 0;
                char m2[256] = {};
                double s = -1;
                int r2 = gCompare(tpl.data(), tpl.data(), &s, &rc, m2);
                ok = ok && r2 == 1 && s >= 0 && s <= 1;
                tpls.push_back(tpl);
            }
            failures += !ok;
            if (!ok) std::printf("iType %d %-7s ret=%d size=%d code=%d FAIL\n", t.iType, names[kind], ret, size, code);
        }
    }
    // cross-type comparisons (different image sizes) must also stay in range
    int crossBad = 0;
    for (size_t i = 0; i < tpls.size(); ++i)
        for (size_t j = 0; j < tpls.size(); j += 3) {
            double s = -1;
            int rc = 0;
            char m2[256] = {};
            int r = gCompare(tpls[i].data(), tpls[j].data(), &s, &rc, m2);
            crossBad += !(r == 1 && s >= 0 && s <= 1);
        }
    failures += crossBad > 0;
    std::printf("robustness    %zu degenerate templates, cross-compare failures=%d %s\n", tpls.size(), crossBad,
                crossBad ? "FAIL" : "OK");

    Result bad = extract(gEnroll, 42, data + "/FVC2000_DB3_B/101_1.tif");
    bool badOk = bad.ret == 0 && bad.code != 0;
    failures += !badOk;
    std::printf("bad iType     ret=%d code=%d msg=\"%s\" %s\n", bad.ret, bad.code, bad.msg.c_str(),
                badOk ? "OK" : "FAIL");
    FreeLibrary(h);
    std::printf(failures ? "FAILED (%d)\n" : "ALL OK\n", failures);
    return failures ? 1 : 0;
}

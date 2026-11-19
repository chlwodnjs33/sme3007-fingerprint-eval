// fpbench: fast experiment loop for the fingerprint algorithm.
//   - extracts every image once, compares all ordered genuine/impostor pairs
//   - reports EER / FMR100 / FMR1000 / ZeroFMR per DB (full + FVC protocols)
//   - appends one row per DB to experiments/results.csv
//
// usage: fpbench [--db dir:iType]... [--set name=value]... [--tag text]
//                [--threads N] [--no-round] [--dump-scores dir]
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "fp/FeatureExtractor.h"
#include "fp/Matcher.h"
#include "fp/PreparedTemplate.h"
#include "metrics.h"
#include "tiff.h"

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

struct Sample {
    std::string name;
    int subject = 0, impression = 0;
    GrayImage img;
    fp::FingerprintTemplate tpl;
    std::unique_ptr<fp::PreparedTemplate> prep;
    fp::ExtractStats st;
    bool ok = false;
    double extractMs = 0;
};

struct DbSpec { std::string dir; int iType; };

void parallelFor(int n, int threads, const std::function<void(int)>& fn) {
    std::atomic<int> next{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t)
        pool.emplace_back([&] {
            for (int i; (i = next.fetch_add(1)) < n;) fn(i);
        });
    for (auto& th : pool) th.join();
}

double ms(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

std::string nowStamp() {
    std::time_t t = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return buf;
}

struct DbResult {
    std::string db;
    Metrics full, fvc;
    double avgMinutiae = 0, avgLambda = 0, extractMs = 0, matchMs = 0;
    int fte = 0, n = 0;
};

DbResult runDb(const DbSpec& spec, const fp::Params& prm, int threads, bool round3, const std::string& dumpDir) {
    DbResult res;
    res.db = fs::path(spec.dir).filename().string();
    std::vector<Sample> S;
    for (auto& e : fs::directory_iterator(spec.dir)) {
        auto ext = e.path().extension().string();
        if (ext != ".tif" && ext != ".tiff") continue;
        Sample s;
        s.name = e.path().stem().string();
        if (std::sscanf(s.name.c_str(), "%d_%d", &s.subject, &s.impression) != 2) continue;
        std::string err;
        if (!readTiff(e.path().string(), s.img, &err)) {
            std::fprintf(stderr, "skip %s: %s\n", s.name.c_str(), err.c_str());
            continue;
        }
        S.push_back(std::move(s));
    }
    std::sort(S.begin(), S.end(), [](const Sample& a, const Sample& b) {
        return a.subject != b.subject ? a.subject < b.subject : a.impression < b.impression;
    });
    res.n = static_cast<int>(S.size());

    parallelFor(res.n, threads, [&](int i) {
        auto t0 = Clock::now();
        Sample& s = S[i];
        try {
            s.tpl = fp::FeatureExtractor(prm).extract(s.img.pixels.data(), s.img.width, s.img.height, &s.st);
            // round-trip through the serialized format, exactly as the DLL would
            const std::vector<uint8_t> bytes = s.tpl.toBytes();
            const fp::FingerprintTemplate rt = fp::FingerprintTemplate::fromBytes(bytes.data(), bytes.size());
            s.prep = std::make_unique<fp::PreparedTemplate>(rt, prm);
            s.ok = true;
        } catch (const std::exception&) {
            s.ok = false;  // failure to enroll: its comparisons are rejected
        }
        s.extractMs = ms(t0, Clock::now());
    });

    struct Pair { int a, b; bool genuine, fvc; double score = -1; };
    std::vector<Pair> P;
    for (int a = 0; a < res.n; ++a)
        for (int b = 0; b < res.n; ++b) {
            if (a == b) continue;
            bool gen = S[a].subject == S[b].subject;
            bool fvc = gen ? S[a].impression < S[b].impression
                           : (S[a].impression == 1 && S[b].impression == 1 && S[a].subject < S[b].subject);
            P.push_back({a, b, gen, fvc});
        }
    const fp::Matcher matcher(prm);
    auto t0 = Clock::now();
    parallelFor(static_cast<int>(P.size()), threads, [&](int i) {
        Pair& p = P[i];
        if (!S[p.a].ok || !S[p.b].ok) return;  // failure -> score stays -1 (reject)
        double s = matcher.compare(*S[p.a].prep, *S[p.b].prep);
        p.score = round3 ? std::round(s * 1000.0) / 1000.0 : s;
    });
    res.matchMs = ms(t0, Clock::now()) * threads / std::max<size_t>(1, P.size());

    std::vector<double> gF, iF, gV, iV;
    for (const auto& p : P) {
        (p.genuine ? gF : iF).push_back(p.score);
        if (p.fvc) (p.genuine ? gV : iV).push_back(p.score);
    }
    res.full = computeMetrics(gF, iF);
    res.fvc = computeMetrics(gV, iV);
    for (const auto& s : S) {
        res.fte += !s.ok;
        res.avgMinutiae += s.tpl.minutiae.size();
        res.avgLambda += s.st.wavelength;
        res.extractMs += s.extractMs;
    }
    res.avgMinutiae /= std::max(1, res.n);
    res.avgLambda /= std::max(1, res.n);
    res.extractMs /= std::max(1, res.n);

    if (!dumpDir.empty()) {
        fs::create_directories(dumpDir);
        std::ofstream o(fs::path(dumpDir) / (res.db + "_scores.csv"));
        o << std::setprecision(17);  // full precision: dumps are compared exactly between builds
        o << "enroll,probe,kind,fvc,score\n";
        for (const auto& p : P)
            o << S[p.a].name << ',' << S[p.b].name << ',' << (p.genuine ? 'G' : 'I') << ',' << p.fvc << ','
              << p.score << '\n';
        std::ofstream q(fs::path(dumpDir) / (res.db + "_samples.csv"));
        q << "sample,ok,minutiae,raw_minutiae,wavelength,fg_pct,extract_ms,clarity\n";
        for (const auto& s : S)
            q << s.name << ',' << s.ok << ',' << s.tpl.minutiae.size() << ',' << s.st.rawMinutiae << ','
              << s.st.wavelength << ',' << s.st.foregroundPct << ',' << s.extractMs << ',' << s.st.clarity << '\n';
    }
    return res;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<DbSpec> dbs;
    fp::Params prm = fp::ParamTable::defaults();
    std::string tag = "run", dumpDir, resultsCsv = "experiments/results.csv";
    int threads = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    bool round3 = true, profiles = true;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value for %s\n", a.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (a == "--db") {
            std::string v = next();
            auto c = v.rfind(':');
            if (c == std::string::npos || c < 2) { std::fprintf(stderr, "--db expects dir:iType\n"); return 2; }
            dbs.push_back({v.substr(0, c), std::stoi(v.substr(c + 1))});
        } else if (a == "--set") {
            std::string v = next();
            auto eq = v.find('=');
            if (eq == std::string::npos || !fp::ParamTable::set(prm, v.substr(0, eq), std::stod(v.substr(eq + 1)))) {
                std::fprintf(stderr, "bad --set %s\n", v.c_str());
                return 2;
            }
        } else if (a == "--tag") tag = next();
        else if (a == "--threads") threads = std::stoi(next());
        else if (a == "--no-round") round3 = false;
        else if (a == "--no-profile") profiles = false;
        else if (a == "--dump-scores") dumpDir = next();
        else if (a == "--results") resultsCsv = next();
        else { std::fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
    }
    if (dbs.empty())
        dbs = {{"data/FVC2000_DB3_B", 1}, {"data/FVC2002_DB3_B", 2}, {"data/FVC2004_DB1_B", 3}};

    const std::string pstr = fp::ParamTable::describeChanges(prm, fp::ParamTable::defaults());
    std::printf("tag=%s  params: %s\n", tag.c_str(), pstr.c_str());
    std::printf("%-15s %7s %7s %7s %7s %7s | %7s %7s | %5s %5s %4s %7s %6s\n", "DB", "EER%", "FMR100", "FMR1k",
                "ZeroFMR", "EERthr", "fvcEER", "fvcF100", "minu", "lam", "FTE", "ext_ms", "mt_ms");

    bool newFile = !fs::exists(resultsCsv);
    if (fs::path(resultsCsv).has_parent_path()) fs::create_directories(fs::path(resultsCsv).parent_path());
    std::ofstream csv(resultsCsv, std::ios::app);
    if (newFile)
        csv << "time,tag,params,db,eer,fmr100,fmr1000,zerofmr,eer_thr,fvc_eer,fvc_fmr100,avg_minutiae,fte,"
               "extract_ms,match_ms\n";

    double sumEer = 0, sumF100 = 0, sumF1k = 0;
    const std::string stamp = nowStamp();
    for (const auto& d : dbs) {
        DbResult r = runDb(d, profiles ? fp::ParamTable::forSensor(prm, d.iType) : prm, threads, round3, dumpDir);
        std::printf("%-15s %7.3f %7.3f %7.3f %7.3f %7.3f | %7.3f %7.3f | %5.1f %5.2f %4d %7.1f %6.2f\n", r.db.c_str(),
                    100 * r.full.eer, 100 * r.full.fmr100, 100 * r.full.fmr1000, 100 * r.full.zeroFmr,
                    r.full.eerThreshold, 100 * r.fvc.eer, 100 * r.fvc.fmr100, r.avgMinutiae, r.avgLambda, r.fte,
                    r.extractMs, r.matchMs);
        csv << stamp << ',' << tag << ",\"" << pstr << "\"," << r.db << ',' << r.full.eer << ',' << r.full.fmr100
            << ',' << r.full.fmr1000 << ',' << r.full.zeroFmr << ',' << r.full.eerThreshold << ',' << r.fvc.eer << ','
            << r.fvc.fmr100 << ',' << r.avgMinutiae << ',' << r.fte << ',' << r.extractMs << ',' << r.matchMs
            << '\n';
        sumEer += r.full.eer, sumF100 += r.full.fmr100, sumF1k += r.full.fmr1000;
    }
    const double n = static_cast<double>(dbs.size());
    std::printf("%-15s %7.3f %7.3f %7.3f\n", "MEAN", 100 * sumEer / n, 100 * sumF100 / n, 100 * sumF1k / n);
    return 0;
}

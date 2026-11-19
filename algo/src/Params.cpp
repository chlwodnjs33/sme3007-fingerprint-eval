#include "fp/Params.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fp {

// ================================================================== 센서 정보
namespace {
const SensorProfile kSensors[] = {
    {1, 448, 478, "FVC2000_DB3"},
    {2, 300, 300, "FVC2002_DB3"},
    {3, 640, 480, "FVC2004_DB1"},
    // K-NBTC 센서 종류 (안내서 표 3-3), 호환을 위해 지원
    {5, 280, 320, "DIG00"},
    {7, 292, 525, "PER00"},
    {8, 248, 292, "NIT00"},
    {9, 288, 320, "HUN00"},
};

// 센서별 예외 값. FVC2004 DB1(iType 3)은 일부러 피부를 크게 늘려 찍은 DB라 탄성(TPS) 재채점을 쓴다.
struct SensorOverride {
    int iType;
    const char* name;
    double value;
};
const SensorOverride kSensorOverrides[] = {
    {3, "tpsMode", 1},
    {3, "tpsPairDist", 12},
    {3, "tpsRdShift", 2},
};
}  // namespace

const SensorProfile* SensorProfile::find(int iType) {
    for (const SensorProfile& s : kSensors)
        if (s.iType == iType) return &s;
    return nullptr;
}

int SensorProfile::typeForSize(int width, int height) {
    for (const SensorProfile& s : kSensors)
        if (s.width == width && s.height == height) return s.iType;
    return 0;
}

// ================================================================== 매개변수 표
const Params& ParamTable::defaults() {
    static const Params params;  // [static 지역 변수] 처음 한 번만 만든다
    return params;
}

const std::vector<ParamTable::Entry>& ParamTable::entries() {
    static const std::vector<Entry> table = [] {
        auto real = [](const char* n, float Params::* m) { return Entry{n, m, nullptr}; };
        auto integer = [](const char* n, int Params::* m) { return Entry{n, nullptr, m}; };
        std::vector<Entry> t = {
            integer("segBlock", &Params::segBlock),         real("segStdRatio", &Params::segStdRatio),
            real("segCohMin", &Params::segCohMin),          integer("normRadius", &Params::normRadius),
            real("oriSigma", &Params::oriSigma),            real("oriSigma2", &Params::oriSigma2),
            integer("enhPasses", &Params::enhPasses),       real("oriSigmaPass2", &Params::oriSigmaPass2),
            integer("localFreq", &Params::localFreq),       real("gaborSigmaU", &Params::gaborSigmaU),
            real("gaborSigmaV", &Params::gaborSigmaV),      integer("gaborBins", &Params::gaborBins),
            real("borderMargin", &Params::borderMargin),    real("traceLen", &Params::traceLen),
            real("filterDist", &Params::filterDist),        real("filterGap", &Params::filterGap),
            integer("maxMinutiae", &Params::maxMinutiae),   integer("minMinutiae", &Params::minMinutiae),
            real("minCoherence", &Params::minCoherence),
            real("qualMin", &Params::qualMin),              real("qualRadius", &Params::qualRadius),
            real("mccR", &Params::mccR),                    integer("mccNS", &Params::mccNS),
            integer("mccND", &Params::mccND),               real("mccSigmaS", &Params::mccSigmaS),
            real("mccSigmaD", &Params::mccSigmaD),          real("mccMuPsi", &Params::mccMuPsi),
            real("mccTauPsi", &Params::mccTauPsi),          real("mccOmega", &Params::mccOmega),
            real("mccMinVC", &Params::mccMinVC),            integer("mccMinM", &Params::mccMinM),
            real("mccMinME", &Params::mccMinME),            real("mccDeltaTheta", &Params::mccDeltaTheta),
            integer("mccMinNP", &Params::mccMinNP),         integer("mccMaxNP", &Params::mccMaxNP),
            real("mccMuP", &Params::mccMuP),                real("mccTauP", &Params::mccTauP),
            integer("mccRelax", &Params::mccRelax),         real("mccWR", &Params::mccWR),
            real("mccRho1Mu", &Params::mccRho1Mu),          real("mccRho1Tau", &Params::mccRho1Tau),
            real("mccRho2Mu", &Params::mccRho2Mu),          real("mccRhoTau", &Params::mccRhoTau),
            integer("mccZeroBase", &Params::mccZeroBase),   real("mccPairW", &Params::mccPairW),
            integer("mccPairSeeds", &Params::mccPairSeeds), real("mccPairDist", &Params::mccPairDist),
            real("mccPairDistK", &Params::mccPairDistK),    real("mccPairAngle", &Params::mccPairAngle),
            real("mccPairMinOverlap", &Params::mccPairMinOverlap), real("mccLocalScale", &Params::mccLocalScale),
            real("scoreTau", &Params::scoreTau),            real("ofW", &Params::ofW),
            integer("ofBlock", &Params::ofBlock),           integer("ofSource", &Params::ofSource),
            real("ofMinOverlap", &Params::ofMinOverlap),    integer("alignJoint", &Params::alignJoint),
            integer("tpsMode", &Params::tpsMode),           integer("tpsMinPairs", &Params::tpsMinPairs),
            real("tpsLambda", &Params::tpsLambda),          real("tpsPairDist", &Params::tpsPairDist),
            integer("tpsRdShift", &Params::tpsRdShift),     integer("houghPeaks", &Params::houghPeaks),
            real("houghRotStep", &Params::houghRotStep),    real("houghTStep", &Params::houghTStep),
            real("houghMaxRot", &Params::houghMaxRot),      integer("symmetric", &Params::symmetric),
            real("rdW", &Params::rdW),                      integer("rdScale", &Params::rdScale),
            integer("rdBlock", &Params::rdBlock),           integer("rdShift", &Params::rdShift),
            integer("scoreMode", &Params::scoreMode),       integer("dirFromField", &Params::dirFromField),
            integer("minuDirField", &Params::minuDirField), integer("mccValid", &Params::mccValid),
            integer("pairOverlapFg", &Params::pairOverlapFg),
        };
        std::sort(t.begin(), t.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
        return t;
    }();
    return table;
}

const ParamTable::Entry* ParamTable::find(const std::string& name) {
    for (const Entry& e : entries())
        if (e.name == name) return &e;
    return nullptr;
}

bool ParamTable::sameValue(const Entry& e, const Params& a, const Params& b) {
    return e.real ? a.*e.real == b.*e.real : a.*e.integer == b.*e.integer;  // .* : 멤버 포인터로 값 읽기
}

bool ParamTable::set(Params& params, const std::string& name, double value) {
    const Entry* e = find(name);
    if (!e) return false;
    if (e->real) params.*(e->real) = static_cast<float>(value);
    else params.*(e->integer) = static_cast<int>(std::lround(value));
    return true;
}

Params ParamTable::forSensor(const Params& base, int iType) {
    Params out = base;
    for (const SensorOverride& o : kSensorOverrides) {
        if (o.iType != iType) continue;
        const Entry* e = find(o.name);
        if (e && sameValue(*e, out, defaults())) set(out, o.name, o.value);
    }
    return out;
}

std::string ParamTable::describeChanges(const Params& params, const Params& base) {
    std::string text;
    char item[64];
    for (const Entry& e : entries()) {
        if (sameValue(e, params, base)) continue;
        if (e.real) std::snprintf(item, sizeof item, "%s=%g", e.name.c_str(), params.*e.real);
        else std::snprintf(item, sizeof item, "%s=%d", e.name.c_str(), params.*e.integer);
        if (!text.empty()) text += ' ';
        text += item;
    }
    return text.empty() ? "default" : text;
}

}  // namespace fp

#include "fp/fpalgo.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <map>

namespace fp {

namespace {
const Profile kProfiles[] = {
    {1, 448, 478, "FVC2000_DB3"},
    {2, 300, 300, "FVC2002_DB3"},
    {3, 640, 480, "FVC2004_DB1"},
    // K-NBTC sensor types (guide table 3-3), supported for compatibility.
    {5, 280, 320, "DIG00"},
    {7, 292, 525, "PER00"},
    {8, 248, 292, "NIT00"},
    {9, 288, 320, "HUN00"},
};

struct Field { float* f = nullptr; int* i = nullptr; };

std::map<std::string, Field> fields(Params& p) {
    return {
        {"segBlock", {nullptr, &p.segBlock}},       {"segStdRatio", {&p.segStdRatio}},
        {"normRadius", {nullptr, &p.normRadius}},   {"oriSigma", {&p.oriSigma}},
        {"gaborSigmaU", {&p.gaborSigmaU}},          {"gaborSigmaV", {&p.gaborSigmaV}},
        {"gaborBins", {nullptr, &p.gaborBins}},     {"borderMargin", {&p.borderMargin}},
        {"traceLen", {&p.traceLen}},                {"filterGap", {&p.filterGap}},                {"filterDist", {&p.filterDist}},
        {"maxMinutiae", {nullptr, &p.maxMinutiae}}, {"mccR", {&p.mccR}},
        {"mccNS", {nullptr, &p.mccNS}},             {"mccND", {nullptr, &p.mccND}},
        {"mccSigmaS", {&p.mccSigmaS}},              {"mccSigmaD", {&p.mccSigmaD}},
        {"mccMuPsi", {&p.mccMuPsi}},                {"mccTauPsi", {&p.mccTauPsi}},
        {"mccOmega", {&p.mccOmega}},                {"mccMinVC", {&p.mccMinVC}},
        {"mccMinM", {nullptr, &p.mccMinM}},         {"mccMinME", {&p.mccMinME}},
        {"mccDeltaTheta", {&p.mccDeltaTheta}},      {"mccMinNP", {nullptr, &p.mccMinNP}},
        {"mccMaxNP", {nullptr, &p.mccMaxNP}},       {"mccMuP", {&p.mccMuP}},
        {"mccTauP", {&p.mccTauP}},                  {"mccRelax", {nullptr, &p.mccRelax}},
        {"mccWR", {&p.mccWR}},
        {"mccRho1Mu", {&p.mccRho1Mu}},              {"mccRho1Tau", {&p.mccRho1Tau}},
        {"mccRho2Mu", {&p.mccRho2Mu}},              {"mccRhoTau", {&p.mccRhoTau}},
        {"mccZeroBase", {nullptr, &p.mccZeroBase}}, {"dirFromField", {nullptr, &p.dirFromField}},
        {"minCoherence", {&p.minCoherence}},         {"segCohMin", {&p.segCohMin}},
        {"oriSigma2", {&p.oriSigma2}},               {"enhPasses", {nullptr, &p.enhPasses}},
        {"oriSigmaPass2", {&p.oriSigmaPass2}},       {"localFreq", {nullptr, &p.localFreq}},
        {"qualMin", {&p.qualMin}},                   {"qualRadius", {&p.qualRadius}},
        {"mccPairW", {&p.mccPairW}},                 {"mccPairSeeds", {nullptr, &p.mccPairSeeds}},
        {"mccPairDist", {&p.mccPairDist}},           {"mccPairDistK", {&p.mccPairDistK}},
        {"mccPairAngle", {&p.mccPairAngle}},         {"mccPairMinOverlap", {&p.mccPairMinOverlap}},
        {"mccLocalScale", {&p.mccLocalScale}},       {"scoreTau", {&p.scoreTau}},
        {"ofW", {&p.ofW}},                           {"ofBlock", {nullptr, &p.ofBlock}},
        {"ofMinOverlap", {&p.ofMinOverlap}},         {"scoreMode", {nullptr, &p.scoreMode}},
        {"alignJoint", {nullptr, &p.alignJoint}},
        {"symmetric", {nullptr, &p.symmetric}},
        {"ofSource", {nullptr, &p.ofSource}},
        {"minuDirField", {nullptr, &p.minuDirField}}, {"mccValid", {nullptr, &p.mccValid}},
        {"pairOverlapFg", {nullptr, &p.pairOverlapFg}},
        {"houghPeaks", {nullptr, &p.houghPeaks}},   {"houghRotStep", {&p.houghRotStep}},
        {"houghTStep", {&p.houghTStep}},             {"houghMaxRot", {&p.houghMaxRot}},
        {"tpsMode", {nullptr, &p.tpsMode}},         {"tpsMinPairs", {nullptr, &p.tpsMinPairs}},
        {"tpsLambda", {&p.tpsLambda}},               {"tpsPairDist", {&p.tpsPairDist}},
        {"tpsRdShift", {nullptr, &p.tpsRdShift}},
        {"rdW", {&p.rdW}},                           {"rdScale", {nullptr, &p.rdScale}},
        {"rdBlock", {nullptr, &p.rdBlock}},         {"rdShift", {nullptr, &p.rdShift}},
    };
}
}  // namespace

const Profile* findProfile(int iType) {
    for (const auto& p : kProfiles)
        if (p.iType == iType) return &p;
    return nullptr;
}

const Params& defaultParams() {
    static const Params p;
    return p;
}

namespace {
struct Override { int iType; const char* name; double value; };
// FVC2004 DB1 (iType 3) was captured with deliberately exaggerated skin distortion: use elastic (TPS) re-scoring.
const Override kSensorOverrides[] = {
    {3, "tpsMode", 1}, {3, "tpsPairDist", 12}, {3, "tpsRdShift", 2},
};
}  // namespace

Params paramsForType(const Params& base, int iType) {
    Params out = base;
    Params def = defaultParams();
    auto fo = fields(out), fd = fields(def);
    for (const auto& o : kSensorOverrides) {
        if (o.iType != iType) continue;
        auto it = fo.find(o.name);
        if (it == fo.end()) continue;
        const Field& d = fd[o.name];
        bool atDefault = it->second.f ? (*it->second.f == *d.f) : (*it->second.i == *d.i);
        if (atDefault) setParam(out, o.name, o.value);
    }
    return out;
}

int typeForSize(int width, int height) {
    for (const auto& p : kProfiles)
        if (p.width == width && p.height == height) return p.iType;
    return 0;
}

bool setParam(Params& p, const std::string& name, double value) {
    auto fs = fields(p);
    auto it = fs.find(name);
    if (it == fs.end()) return false;
    if (it->second.f) *it->second.f = static_cast<float>(value);
    else *it->second.i = static_cast<int>(std::lround(value));
    return true;
}

std::string paramsToString(const Params& p, const Params& base) {
    Params a = p, b = base;
    auto fa = fields(a), fb = fields(b);
    std::string s;
    char buf[64];
    for (auto& [k, v] : fa) {
        const Field& w = fb[k];
        bool diff = v.f ? (*v.f != *w.f) : (*v.i != *w.i);
        if (!diff) continue;
        if (v.f) std::snprintf(buf, sizeof buf, "%s=%g", k.c_str(), *v.f);
        else std::snprintf(buf, sizeof buf, "%s=%d", k.c_str(), *v.i);
        if (!s.empty()) s += ' ';
        s += buf;
    }
    return s.empty() ? "default" : s;
}

}  // namespace fp

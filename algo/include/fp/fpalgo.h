// Fingerprint recognition core API (used by the KISA DLL wrapper and the bench).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace fp {

enum MinutiaType : uint8_t { kEnding = 1, kBifurcation = 2 };

struct Minutia {
    float x = 0, y = 0;
    float theta = 0;      // radians, [0, 2pi)
    uint8_t type = 0;     // MinutiaType
    uint8_t quality = 0;  // 0..100
};

struct Template {
    int width = 0, height = 0;
    std::vector<Minutia> minutiae;
    // block orientation field: ofDir in degrees [0,180), 255 = background; ofQual = ridge clarity 0..255
    int ofBlock = 0, ofW = 0, ofH = 0;
    std::vector<uint8_t> ofDir, ofQual;
    // downsampled enhanced ridge image: 0 = background, otherwise 128 + response (2..254)
    int rdScale = 0, rdW = 0, rdH = 0;
    std::vector<uint8_t> ridge;
};

// Image geometry for each iType (the KISA API passes no width/height).
struct Profile { int iType; int width; int height; const char* name; };
const Profile* findProfile(int iType);

// Tunable parameters. Defaults are the "production" values compiled into the DLL.
struct Params {
    // segmentation
    int   segBlock      = 16;
    float segStdRatio   = 0.30f;   // block std threshold relative to 90th percentile
    float segCohMin     = 0.2f;    // block mean orientation coherence threshold
    // normalization / orientation
    int   normRadius    = 12;
    float oriSigma      = 13.0f;
    float oriSigma2     = 0.0f;    // >0: coherence-weighted second smoothing pass (px)
    int   enhPasses     = 2;       // >1: re-estimate orientation on the enhanced image and filter again
    float oriSigmaPass2 = 5.0f;    // orientation smoothing used on the enhanced image
    int   localFreq     = 0;       // 1: per-region ridge wavelength in the Gabor filter
    // gabor
    float gaborSigmaU   = 0.50f;   // x wavelength, across ridges
    float gaborSigmaV   = 0.50f;   // x wavelength, along ridges
    int   gaborBins     = 16;
    // minutiae
    float borderMargin  = 1.3f;    // x wavelength, distance from mask border
    float traceLen      = 1.0f;    // x wavelength
    float filterDist    = 1.0f;    // x wavelength
    float filterGap     = 0.0f;    // x wavelength: drop collinear facing ending pairs up to this distance (0 = off)
    int   maxMinutiae   = 120;
    float minCoherence  = 0.0f;    // drop minutiae whose local orientation coherence is lower
    float qualMin       = 0.3f;    // drop minutiae whose local ridge clarity is lower
    float qualRadius    = 1.0f;    // x wavelength, window radius of the clarity map
    // MCC matcher
    float mccR          = 70.0f;
    int   mccNS         = 16;
    int   mccND         = 6;
    float mccSigmaS     = 28.0f / 3.0f;
    float mccSigmaD     = 2.0f * 3.14159265f / 9.0f;
    float mccMuPsi      = 0.01f;
    float mccTauPsi     = 400.0f;
    float mccOmega      = 50.0f;
    float mccMinVC      = 0.75f;
    int   mccMinM       = 2;
    float mccMinME      = 0.60f;
    float mccDeltaTheta = 3.14159265f / 2.0f;
    int   mccMinNP      = 4;
    int   mccMaxNP      = 12;
    float mccMuP        = 20.0f;
    float mccTauP       = 0.4f;
    int   mccRelax      = 5;       // 0 = plain LSS, >0 = LSS-R iterations
    float mccWR         = 0.5f;
    float mccRho1Mu     = 5.0f;    // relaxation: distance consistency (px)
    float mccRho1Tau    = -1.6f;
    float mccRho2Mu     = 3.14159265f / 12.0f;  // relaxation: angle consistency (rad)
    float mccRhoTau     = -30.0f;
    int   mccZeroBase   = 1;       // 1 = subtract Psi(0) so empty cells contribute nothing
    // global pairing consolidation (fused with the MCC local score)
    float mccPairW      = 0.2f;    // fusion weight of the pairing score, 0 = off
    int   mccPairSeeds  = 30;      // top candidate pairs tried as alignment anchors
    float mccPairDist   = 12.0f;   // px, pairing distance tolerance at the anchor
    float mccPairDistK  = 0.05f;   // tolerance growth per px away from the anchor (distortion)
    float mccPairAngle  = 3.14159265f / 6.0f;
    float mccPairMinOverlap = 15.0f;  // minimum overlap count used for normalization
    float mccLocalScale = 4.0f;    // scale of the MCC local score before fusion
    float scoreTau      = 0.3f;    // >0: final score = 1 - exp(-s / tau)
    // orientation-field similarity after alignment (fused)
    float ofW           = 0.15f;    // fusion weight, 0 = off
    int   ofBlock       = 12;      // px per orientation block stored in the template
    int   ofSource      = 0;       // 0: final (second-pass) orientation, 1: first-pass smoothed orientation
    float ofMinOverlap  = 0.25f;   // overlap blocks / smaller foreground below this are penalized
    int   alignJoint    = 1;
    // elastic (thin-plate spline) re-scoring after the rigid alignment
    int   tpsMode       = 0;       // 0 off, 1 replace, 2 max, 3 rigid grid (diagnostic), 4 average with rigid scores
    int   tpsMinPairs   = 6;       // minimum correspondences to fit the TPS
    float tpsLambda     = 0.1f;    // regularization relative to the mean kernel value
    float tpsPairDist   = 8.0f;    // px, pairing tolerance after warping
    int   tpsRdShift    = 1;       // ridge-correlation shift search radius after warping
    int   houghPeaks    = 0;       // extra alignment hypotheses from Hough voting over all minutia pairs
    float houghRotStep  = 10.0f;   // degrees
    float houghTStep    = 16.0f;   // px
    float houghMaxRot   = 60.0f;   // degrees
    int   symmetric     = 1;       // 1: average of A->B and B->A matching       // 1: pick the alignment by pairing + orientation score jointly
    // ridge-pattern correlation (enhanced image stored downsampled in the template)
    float rdW           = 0.15f;    // fusion weight, 0 = off
    int   rdScale       = 2;       // downsampling factor of the stored ridge image (0 = not stored)
    int   rdBlock       = 8;       // correlation block (stored-image px)
    int   rdShift       = 2;       // per-block shift search radius (stored-image px)
    int   scoreMode     = 0;       // 0 fused, 1 MCC local, 2 pairing, 3 orientation field, 4 ridge correlation
    // minutia direction: 0 = ridge trace only, 1 = orientation field + trace for the pi ambiguity
    int   dirFromField  = 1;
    int   minuDirField  = 1;       // field used to snap minutia directions: 0 final (second pass), 1 first-pass smooth
    int   mccValid      = 1;       // MCC cell validity: 0 convex hull + omega, 1 foreground blocks, 2 both
    int   pairOverlapFg = 1;       // 1: pairing overlap counts use the other template's foreground blocks
};

const Params& defaultParams();
// Sensor-specific profile: `base` with the overrides for iType applied. An override only replaces a value that
// still equals the global default, so explicit experiment settings win.
Params paramsForType(const Params& base, int iType);
int typeForSize(int width, int height);  // iType of a sensor profile with this image size, 0 if none
bool setParam(Params& p, const std::string& name, double value);   // for experiments
std::string paramsToString(const Params& p, const Params& base);   // only changed values

struct ExtractStats { float wavelength = 0; int foregroundPct = 0; int rawMinutiae = 0; float clarity = 0; };

// Intermediate images for visual debugging (8-bit, width*height each).
struct ExtractDebug {
    std::vector<uint8_t> mask, enhanced, binary, skeleton, orientation, coherence;
    std::vector<Minutia> rawMinutiae;
};

// Feature extraction. Never throws; returns false on unusable input.
bool extract(const uint8_t* pixels, int width, int height, const Params& prm,
             Template& out, ExtractStats* stats = nullptr, ExtractDebug* debug = nullptr);

// Matching: precompute per-template data once, then compare.
struct PreparedTemplate;  // opaque
struct PreparedDeleter { void operator()(PreparedTemplate*) const; };
using PreparedPtr = std::unique_ptr<PreparedTemplate, PreparedDeleter>;
PreparedPtr prepare(const Template& t, const Params& prm);
double match(const PreparedTemplate& a, const PreparedTemplate& b, const Params& prm); // [0,1]

// Serialization (template bytes handed to the evaluator).
std::vector<uint8_t> serialize(const Template& t);
bool deserialize(const uint8_t* data, size_t maxLen, Template& out);

}  // namespace fp

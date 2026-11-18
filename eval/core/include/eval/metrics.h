// Performance metrics exactly as defined in the project specification (pp. 7-9):
//   FMR(t)  = N_I,s>=t / N_I                                (N_I: all predefined impostor attempts)
//   FNMR(t) = (N_G,EF + N_G,MF + N_G,s<t) / N_G             (N_G: all predefined genuine attempts)
//   EER     = FVC estimate from t1/t2 (exact t used when FMR(t) = FNMR(t))
//   EER*    = EER using only the successful comparisons in numerators and denominators
//   ZeroFMR, ZeroFNMR, FMR100, FMR1000 (+FMR10000 for the DET plot), FTE, FTA, REJ_genuine, REJ_impostor
#pragma once
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace fpe {

// Outcome of one planned comparison for metric purposes.
enum class AttemptOutcome {
    Ok,             // the matcher returned a valid score
    EnrollFailure,  // the enrollment template is missing  -> N_EF
    ProbeFailure,   // the attempt (probe) template is missing -> counted per MetricOptions
    MatchFailure,   // the comparison itself failed (FAIL / TIMEOUT / CRASH / MISMATCH) -> N_MF
};

struct ScoredAttempt {
    bool genuine = false;
    AttemptOutcome outcome = AttemptOutcome::Ok;
    double score = 0;
};

struct MetricOptions {
    // The specification defines N_EF and N_MF only; a missing probe template (FTA) has to be assigned to one.
    enum class ProbeFailure { AsEnrollFailure, AsMatchFailure } probeFailure = ProbeFailure::AsEnrollFailure;
    // EER: FVC t1/t2 estimate (specification) or linear interpolation of the FMR/FNMR crossing.
    enum class EerMethod { FvcEstimate, Interpolated } eerMethod = EerMethod::FvcEstimate;
};

struct ErrorPoint {
    double t, fmr, fnmr;
};

struct EerResult {
    double eer = std::numeric_limits<double>::quiet_NaN();
    double low = eer, high = eer;  // [EER_low, EER_high]
    double t1 = eer, t2 = eer;     // thresholds bracketing the crossing
    bool exact = false;            // a threshold with FMR == FNMR exists
    double threshold() const { return exact ? t1 : 0.5 * (t1 + t2); }
};

struct OperatingPoint {
    double value = std::numeric_limits<double>::quiet_NaN();  // the reported rate (NaN = not reachable)
    double threshold = std::numeric_limits<double>::quiet_NaN();
    bool defined() const { return !std::isnan(value); }
};

struct Metrics {
    // attempt counts
    size_t nG = 0, nI = 0;                 // predefined attempts
    size_t nGEF = 0, nGMF = 0, nGAttempted = 0, nGOk = 0;
    size_t nIEF = 0, nIMF = 0, nIAttempted = 0, nIOk = 0;
    // template creation
    size_t nEnroll = 0, nEnrollFail = 0, nProbe = 0, nProbeFail = 0;

    double fte = 0, fta = 0, rejGenuine = 0, rejImpostor = 0;
    EerResult eer, eerStar;
    OperatingPoint zeroFmr, zeroFnmr, fmr100, fmr1000, fmr10000;

    std::vector<ErrorPoint> curve;      // FMR(t), FNMR(t) for every distinct score (ascending t)
    std::vector<ErrorPoint> curveStar;  // FMR*(t), FNMR*(t)
    std::vector<double> genuineScores, impostorScores;  // successful comparisons only (sorted)
};

Metrics computeMetrics(const std::vector<ScoredAttempt>& attempts, size_t nEnroll, size_t nEnrollFail, size_t nProbe,
                       size_t nProbeFail, const MetricOptions& opt = {});

// Building blocks (exposed for unit tests)
EerResult fvcEer(const std::vector<ErrorPoint>& curve);
EerResult interpolatedEer(const std::vector<ErrorPoint>& curve);

}  // namespace fpe

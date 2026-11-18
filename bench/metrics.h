// Verification-performance metrics (FVC definitions).
// A failed comparison is passed as a negative score: it never accepts.
#pragma once
#include <vector>

struct Metrics {
    int nGen = 0, nImp = 0;
    double eer = 0, eerLow = 0, eerHigh = 0, eerThreshold = 0;
    double fmr100 = 0, fmr1000 = 0, fmr10000 = 0, zeroFmr = 0, zeroFnmr = 0;
};

Metrics computeMetrics(std::vector<double> genuine, std::vector<double> impostor);

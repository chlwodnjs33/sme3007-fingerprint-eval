// 성능 지표의 자료 구조 (명세 7~9쪽의 정의를 그대로 따른다).
//   FMR(t)  = N_I,s>=t / N_I                         (N_I: 사전 정의된 전체 타인 시도 수)
//   FNMR(t) = (N_G,EF + N_G,MF + N_G,s<t) / N_G      (N_G: 사전 정의된 전체 본인 시도 수)
//   EER     = FVC 방식 t1/t2 추정 (FMR(t) = FNMR(t)인 t가 있으면 그 값)
//   EER*    = 성공한 비교만으로 구한 EER
//   ZeroFMR, ZeroFNMR, FMR100, FMR1000 (+ DET 그래프용 FMR10000), FTE, FTA, REJ_genuine, REJ_impostor
// 계산은 MetricsCalculator, EER 계산 방법은 EerEstimator가 맡는다.
#pragma once
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace fpe {

// 계획된 비교 한 번이 지표 계산에서 어떻게 분류되는지
enum class AttemptOutcome {
    Ok,             // 점수를 얻음
    EnrollFailure,  // 등록 템플릿이 없음 → N_EF
    ProbeFailure,   // 인식 템플릿이 없음 → MetricOptions에 따라 N_EF 또는 N_MF
    MatchFailure,   // 비교 자체가 실패 (FAIL / TIMEOUT / CRASH / MISMATCH) → N_MF
};

struct ScoredAttempt {
    bool genuine = false;
    AttemptOutcome outcome = AttemptOutcome::Ok;
    double score = 0;
};

// 명세: "특정 항목은 적용 수식 선택"
struct MetricOptions {
    // 명세에는 N_EF와 N_MF만 있으므로, 인식 템플릿 실패(FTA)를 둘 중 어디에 넣을지 고른다.
    enum class ProbeFailure { AsEnrollFailure, AsMatchFailure } probeFailure = ProbeFailure::AsEnrollFailure;
    // EER: 명세의 FVC t1/t2 추정 또는 FMR/FNMR 교차점 선형 보간
    enum class EerMethod { FvcEstimate, Interpolated } eerMethod = EerMethod::FvcEstimate;
};

// 사전 정의된 템플릿 수와 실패 수 (FTE, FTA 계산용)
struct TemplateCounts {
    size_t enrolled = 0, enrollFailed = 0;
    size_t probes = 0, probeFailed = 0;
};

// 임계값 t 하나에서의 오류율
struct ErrorPoint {
    double t, fmr, fnmr;
};

struct EerResult {
    double eer = std::numeric_limits<double>::quiet_NaN();
    double low = eer, high = eer;  // [EER_low, EER_high]
    double t1 = eer, t2 = eer;     // 교차점을 감싸는 두 임계값
    bool exact = false;            // FMR == FNMR 인 임계값이 있음
    double threshold() const { return exact ? t1 : 0.5 * (t1 + t2); }
};

// "FMR이 x 이하일 때의 최저 FNMR" 같은 운용점
struct OperatingPoint {
    double value = std::numeric_limits<double>::quiet_NaN();  // 보고할 비율 (NaN = 도달 불가)
    double threshold = std::numeric_limits<double>::quiet_NaN();
    bool defined() const { return !std::isnan(value); }
};

struct Metrics {
    // 시도 횟수
    size_t nG = 0, nI = 0;  // 사전 정의된 시도
    size_t nGEF = 0, nGMF = 0, nGAttempted = 0, nGOk = 0;
    size_t nIEF = 0, nIMF = 0, nIAttempted = 0, nIOk = 0;
    // 템플릿 생성
    size_t nEnroll = 0, nEnrollFail = 0, nProbe = 0, nProbeFail = 0;

    double fte = 0, fta = 0, rejGenuine = 0, rejImpostor = 0;
    EerResult eer, eerStar;
    OperatingPoint zeroFmr, zeroFnmr, fmr100, fmr1000, fmr10000;

    std::vector<ErrorPoint> curve;      // 관측된 모든 점수에서의 FMR(t), FNMR(t) (t 오름차순)
    std::vector<ErrorPoint> curveStar;  // FMR*(t), FNMR*(t)
    std::vector<double> genuineScores, impostorScores;  // 성공한 비교의 점수 (정렬됨)
};

}  // namespace fpe

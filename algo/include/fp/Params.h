// 알고리즘 매개변수와 센서 정보.
//
// Params의 기본값이 DLL에 들어가는 "제품" 값이다. 실험 도구(fpbench)는 ParamTable로 이름을 써서 값을 바꾼다.
#pragma once
#include <string>
#include <vector>

namespace fp {

struct Params {
    // 배경 분리
    int   segBlock      = 16;
    float segStdRatio   = 0.30f;   // 블록 표준편차 기준 (90번째 백분위수에 대한 비율)
    float segCohMin     = 0.2f;    // 블록 평균 방향 일관성 기준
    // 정규화 / 방향
    int   normRadius    = 12;
    float oriSigma      = 13.0f;
    float oriSigma2     = 0.0f;    // >0: 일관성 가중 2차 평활 (px)
    int   enhPasses     = 2;       // >1: 강화 영상에서 방향을 다시 구하고 다시 필터링
    float oriSigmaPass2 = 5.0f;    // 강화 영상의 방향 평활
    int   localFreq     = 0;       // 1: 영역별 융선 간격을 Gabor 필터에 사용
    // Gabor 필터
    float gaborSigmaU   = 0.50f;   // x 융선 간격, 융선을 가로지르는 방향
    float gaborSigmaV   = 0.50f;   // x 융선 간격, 융선을 따라가는 방향
    int   gaborBins     = 16;
    // 특징점
    float borderMargin  = 1.3f;    // x 융선 간격, 지문 영역 경계에서 떨어진 거리
    float traceLen      = 1.0f;    // x 융선 간격
    float filterDist    = 1.0f;    // x 융선 간격
    float filterGap     = 0.0f;    // x 융선 간격: 마주 보는 끝점 쌍을 지우는 거리 (0 = 끔)
    int   maxMinutiae   = 120;
    int   minMinutiae   = 3;       // 이보다 적으면 지문이 아닌 영상(빈 영상 등)으로 보고 추출 실패 처리
                                   // (FVC 영상 240장의 최소값은 11개라 정상 지문은 걸리지 않는다)
    float minCoherence  = 0.0f;    // 방향 일관성이 이보다 낮은 특징점 제외
    float qualMin       = 0.3f;    // 융선 선명도가 이보다 낮은 특징점 제외
    float qualRadius    = 1.0f;    // x 융선 간격, 선명도 계산 창 반지름
    // MCC 매처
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
    int   mccRelax      = 5;       // 0 = 단순 LSS, >0 = LSS-R 반복 횟수
    float mccWR         = 0.5f;
    float mccRho1Mu     = 5.0f;    // 이완: 거리 일치 (px)
    float mccRho1Tau    = -1.6f;
    float mccRho2Mu     = 3.14159265f / 12.0f;  // 이완: 각도 일치 (rad)
    float mccRhoTau     = -30.0f;
    int   mccZeroBase   = 1;       // 1 = Psi(0)을 빼서 빈 칸이 점수에 기여하지 않게
    // 전역 짝짓기 (MCC 국소 점수와 결합)
    float mccPairW      = 0.2f;    // 짝짓기 점수 가중치, 0 = 끔
    int   mccPairSeeds  = 30;      // 정렬 기준으로 시도할 상위 후보 쌍 수
    float mccPairDist   = 12.0f;   // px, 기준점에서의 짝짓기 거리 허용치
    float mccPairDistK  = 0.05f;   // 기준점에서 멀어질수록 늘어나는 허용치 (px 당, 피부 늘어남 대비)
    float mccPairAngle  = 3.14159265f / 6.0f;
    float mccPairMinOverlap = 15.0f;  // 정규화에 쓰는 최소 겹침 수
    float mccLocalScale = 4.0f;    // 결합 전 MCC 국소 점수 배율
    float scoreTau      = 0.3f;    // >0: 최종 점수 = 1 - exp(-s / tau)
    // 정렬 후 방향장 유사도 (결합)
    float ofW           = 0.15f;   // 결합 가중치, 0 = 끔
    int   ofBlock       = 12;      // 템플릿에 저장하는 방향 블록 크기 (px)
    int   ofSource      = 0;       // 0: 최종(2차) 방향, 1: 1차 평활 방향
    float ofMinOverlap  = 0.25f;   // 겹친 블록 / 작은 쪽 지문 영역이 이보다 작으면 감점
    int   alignJoint    = 1;       // 1: 짝짓기 + 방향장 점수로 함께 정렬 선택
    // 강체 정렬 뒤 탄성(thin-plate spline) 재채점
    int   tpsMode       = 0;       // 0 끔, 1 교체, 2 최댓값, 3 강체 격자(진단용), 4 강체 점수와 평균
    int   tpsMinPairs   = 6;       // TPS를 맞추는 최소 대응 수
    float tpsLambda     = 0.1f;    // 평균 커널 값에 대한 정규화 비율
    float tpsPairDist   = 8.0f;    // px, 변형 후 짝짓기 허용치
    int   tpsRdShift    = 1;       // 변형 후 융선 상관의 이동 탐색 반지름
    int   houghPeaks    = 0;       // 모든 특징점 쌍의 Hough 투표로 추가 정렬 후보
    float houghRotStep  = 10.0f;   // 도
    float houghTStep    = 16.0f;   // px
    float houghMaxRot   = 60.0f;   // 도
    int   symmetric     = 1;       // 1: A->B 와 B->A 매칭의 평균
    // 융선 패턴 상관 (템플릿에 축소 저장한 강화 영상)
    float rdW           = 0.15f;   // 결합 가중치, 0 = 끔
    int   rdScale       = 2;       // 저장 융선 영상의 축소 배율 (0 = 저장 안 함)
    int   rdBlock       = 8;       // 상관 블록 (저장 영상 px)
    int   rdShift       = 2;       // 블록별 이동 탐색 반지름 (저장 영상 px)
    int   scoreMode     = 0;       // 0 결합, 1 MCC 국소, 2 짝짓기, 3 방향장, 4 융선 상관
    // 특징점 방향: 0 = 융선 추적만, 1 = 방향장 + 추적(pi 모호성 해결)
    int   dirFromField  = 1;
    int   minuDirField  = 1;       // 특징점 방향을 맞출 방향장: 0 최종(2차), 1 1차 평활
    int   mccValid      = 1;       // MCC 칸 유효성: 0 볼록 껍질 + omega, 1 지문 영역 블록, 2 둘 다
    int   pairOverlapFg = 1;       // 1: 짝짓기 겹침 수를 상대 템플릿의 지문 영역 블록으로 센다
};

// 이름으로 매개변수를 다루는 표 (실험 도구의 --set name=value, 센서별 설정)
//
// [멤버 포인터] float Params::* 는 "Params 안의 어떤 float 멤버"를 가리킨다.
// 이름 → 멤버 포인터 표 하나로 모든 매개변수를 읽고 쓴다.
// [static 멤버 함수만 있는 클래스] 상태가 없으므로 객체를 만들지 않는다.
class ParamTable {
public:
    ParamTable() = delete;

    static const Params& defaults();
    // 센서별 설정: base에 iType의 예외 값을 적용한다. 기본값 그대로인 항목만 바꾸므로 실험 설정이 우선한다.
    static Params forSensor(const Params& base, int iType);
    static bool set(Params& params, const std::string& name, double value);  // 없는 이름이면 false
    static std::string describeChanges(const Params& params, const Params& base);  // 바뀐 값만 "a=1 b=2"

private:
    struct Entry {
        std::string name;
        float Params::* real = nullptr;   // float 매개변수면 여기
        int Params::* integer = nullptr;  // int 매개변수면 여기
    };
    static const std::vector<Entry>& entries();  // 이름 순서로 정렬
    static const Entry* find(const std::string& name);
    static bool sameValue(const Entry& e, const Params& a, const Params& b);
};

// 센서 정보 (KISA API는 영상 크기를 넘기지 않으므로 iType으로 크기를 안다)
struct SensorProfile {
    int iType;
    int width, height;
    const char* name;

    static const SensorProfile* find(int iType);    // 없으면 nullptr
    static int typeForSize(int width, int height);  // 그 크기의 센서 iType, 없으면 0
};

}  // namespace fp

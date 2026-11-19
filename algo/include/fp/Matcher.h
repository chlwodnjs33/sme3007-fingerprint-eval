// 두 지문 템플릿 비교 (점수 0..1, 같은 손가락일수록 큼).
//
// 점수 = 다음 네 가지의 가중 결합
//   1) MCC 국소 유사도 (LSS-R): 특징점 주변 실린더끼리의 유사도 + 기하 일관성 이완
//   2) 전역 짝짓기: 정렬 후 1:1로 짝지어지는 특징점 비율
//   3) 방향장 유사도   4) 융선 패턴 상관
// FVC2004 DB1처럼 피부가 크게 늘어난 DB는 강체 정렬 뒤 탄성(TPS) 정렬로 2)~4)를 다시 계산한다.
#pragma once
#include "fp/Params.h"
#include "fp/PreparedTemplate.h"

namespace fp {

class Matcher {
public:
    explicit Matcher(const Params& params) : m_params(params) {}

    double compare(const PreparedTemplate& a, const PreparedTemplate& b) const;  // symmetric이면 A→B, B→A 평균

private:
    double compareOneWay(const PreparedTemplate& a, const PreparedTemplate& b) const;
    Params m_params;
};

}  // namespace fp

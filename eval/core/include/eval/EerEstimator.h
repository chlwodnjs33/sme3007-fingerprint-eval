// EER 계산 방법의 추상 기반 클래스.
//
// 명세는 리포트 항목 중 "특정 항목은 적용 수식 선택"을 요구한다. EER을 구하는 수식마다 클래스를 하나씩 두고,
// 사용자가 고른 방법의 객체를 만들어 기반 클래스 포인터로 호출한다.
//
// [가상 함수 / 다형성]  EerEstimator (추상)
//                          └ FvcEerEstimator              명세의 FVC t1/t2 추정        FvcEerEstimator.h
//                               └ InterpolatedEerEstimator  교차점 선형 보간            InterpolatedEerEstimator.h
// [기반 클래스 함수 호출] InterpolatedEerEstimator는 교차점을 못 찾으면 FvcEerEstimator::estimate()를 부른다.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "eval/Metrics.h"

namespace fpe {

class EerEstimator {
public:
    virtual ~EerEstimator() = default;
    virtual EerResult estimate(const std::vector<ErrorPoint>& curve) const = 0;
    virtual std::string name() const = 0;  // 리포트에 적는 이름

    static std::unique_ptr<EerEstimator> create(MetricOptions::EerMethod method);  // [static 팩토리 함수]

protected:
    // [protected] 파생 클래스들이 함께 쓰는 도구: FNMR = FMR인 점이 곡선에 있을 때의 결과
    static EerResult exactAt(const ErrorPoint& p);
};

}  // namespace fpe

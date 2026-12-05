// 등록 규칙 (명세의 "등록용 지문 결정 규칙"): 손가락 하나의 영상 목록(순번 순)에서 등록할 영상을 고른다.
//
// [상속 + 가상 함수] 규칙 종류마다 고르는 방법(select)만 다르다. 추상 기반 클래스가 인터페이스를 정하고,
// 파생 클래스가 각자의 방법으로 select()를 재정의한다. PlanGenerator는 기반 클래스 포인터만 사용하므로
// 새 규칙을 추가할 때 PlanGenerator를 고칠 필요가 없다.
//
//   EnrollRule (추상) ─ EnrollAll, EnrollFirst, EnrollSelected, EnrollRandom
#pragma once
#include <memory>
#include <vector>

#include "eval/Database.h"
#include "eval/Plan.h"
#include "eval/Rng.h"

namespace fpe {

class EnrollRule {
public:
    virtual ~EnrollRule() = default;
    virtual std::vector<int> select(const Database& db, const std::vector<int>& impressions, Rng& rng) const = 0;
    static std::unique_ptr<EnrollRule> create(const PlanRules& rules);  // [static 팩토리 함수]
};

}  // namespace fpe

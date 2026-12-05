// 타인 비교 규칙 (명세의 "타인비교 조합 결정 규칙"): 등록 영상 하나와 비교할 다른 손가락의 영상을 고른다.
//
// [상속 + 가상 함수] EnrollRule.h 와 같은 구조.
//
//   ImpostorRule (추상) ─ ImpostorNone, ImpostorAll, ImpostorSelectedImpression, ImpostorRandom
#pragma once
#include <memory>
#include <vector>

#include "eval/Database.h"
#include "eval/Plan.h"
#include "eval/Rng.h"

namespace fpe {

class ImpostorRule {
public:
    virtual ~ImpostorRule() = default;
    virtual std::vector<int> select(const Database& db, int enrolled, Rng& rng) const = 0;
    static std::unique_ptr<ImpostorRule> create(const PlanRules& rules);  // [static 팩토리 함수]

protected:
    // [protected] 파생 클래스들이 함께 쓰는 도구 함수: 다른 손가락의 모든 영상
    static std::vector<int> otherSubjects(const Database& db, int enrolled);
};

}  // namespace fpe

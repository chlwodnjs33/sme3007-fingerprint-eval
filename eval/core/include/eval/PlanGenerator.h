// 시험 규칙(PlanRules)과 테스트 DB로 시험 계획(Plan)을 만든다.
//
//   1) 손가락마다 EnrollRule로 등록 영상을 고른다.
//   2) 등록 영상마다 GenuineRule로 본인 비교, ImpostorRule로 타인 비교 상대를 고른다.
//   3) 같은 영상끼리(또는 내용이 같은 영상끼리)의 비교는 빼고, 실행 순서를 섞는다.
// 같은 규칙과 seed면 언제나 같은 계획이 나온다.
#pragma once
#include <memory>
#include <set>
#include <utility>

#include "eval/Plan.h"
#include "eval/EnrollRule.h"
#include "eval/GenuineRule.h"
#include "eval/ImpostorRule.h"

namespace fpe {

class PlanGenerator {
public:
    PlanGenerator(const Database& db, const PlanRules& rules);
    Plan generate();

private:
    void selectEnrollments();
    void addGenuineComparisons();
    void addImpostorComparisons();
    void addComparison(int enroll, int probe, bool genuine);

    const Database& m_db;  // [참조 멤버] 생성자 초기화 목록에서만 초기화할 수 있다
    PlanRules m_rules;
    Rng m_rng;
    std::unique_ptr<EnrollRule> m_enrollRule;
    std::unique_ptr<GenuineRule> m_genuineRule;
    std::unique_ptr<ImpostorRule> m_impostorRule;

    Plan m_plan;
    std::vector<int> m_enrolled;            // 등록 영상 (선택 순서)
    std::vector<char> m_isEnrolled;         // 영상별 등록 여부
    std::set<std::pair<int, int>> m_added;  // 이미 넣은 (등록, 인식) 쌍
};

}  // namespace fpe

// 시험 규칙 클래스들: 명세의 "등록용 지문 결정 규칙 / 본인비교 조합 결정 규칙 / 타인비교 조합 결정 규칙".
//
// [상속 + 가상 함수] 규칙 종류마다 고르는 방법(select)만 다르다. 추상 기반 클래스가 인터페이스를 정하고,
// 파생 클래스가 각자의 방법으로 select()를 재정의한다. PlanGenerator는 기반 클래스 포인터만 사용하므로
// 새 규칙을 추가할 때 PlanGenerator를 고칠 필요가 없다.
//
//   EnrollRule   ─ EnrollAll, EnrollFirst, EnrollSelected, EnrollRandom
//   GenuineRule  ─ GenuineNone, GenuineAllOrdered, GenuineAllUnordered, GenuineRandom
//   ImpostorRule ─ ImpostorNone, ImpostorAll, ImpostorSelectedImpression, ImpostorRandom
#pragma once
#include <memory>
#include <vector>

#include "eval/Database.h"
#include "eval/Plan.h"
#include "eval/Rng.h"

namespace fpe {

// ================================================================== 등록 규칙
// 손가락 하나의 영상 목록(순번 순)에서 등록할 영상을 고른다.
class EnrollRule {
public:
    virtual ~EnrollRule() = default;
    virtual std::vector<int> select(const Database& db, const std::vector<int>& impressions, Rng& rng) const = 0;
    static std::unique_ptr<EnrollRule> create(const PlanRules& rules);  // [static 팩토리 함수]
};

class EnrollAll final : public EnrollRule {  // 모든 영상
public:
    std::vector<int> select(const Database& db, const std::vector<int>& impressions, Rng& rng) const override;
};

class EnrollFirst final : public EnrollRule {  // 손가락별 첫 영상
public:
    std::vector<int> select(const Database& db, const std::vector<int>& impressions, Rng& rng) const override;
};

class EnrollSelected final : public EnrollRule {  // 지정한 순번들
public:
    explicit EnrollSelected(std::vector<int> indices) : m_indices(std::move(indices)) {}
    std::vector<int> select(const Database& db, const std::vector<int>& impressions, Rng& rng) const override;

private:
    std::vector<int> m_indices;
};

class EnrollRandom final : public EnrollRule {  // 손가락별 무작위 k장
public:
    explicit EnrollRandom(int k) : m_k(k) {}
    std::vector<int> select(const Database& db, const std::vector<int>& impressions, Rng& rng) const override;

private:
    int m_k;
};

// ================================================================== 본인 비교 규칙
// 등록 영상 하나와 비교할 같은 손가락의 영상을 고른다.
// candidates: 같은 손가락의 다른 영상들, isEnrolled: 영상별 등록 여부
class GenuineRule {
public:
    virtual ~GenuineRule() = default;
    virtual std::vector<int> select(int enrolled, std::vector<int> candidates, const std::vector<char>& isEnrolled,
                                    Rng& rng) const = 0;
    static std::unique_ptr<GenuineRule> create(const PlanRules& rules);
};

class GenuineNone final : public GenuineRule {  // 본인 비교 안 함
public:
    std::vector<int> select(int, std::vector<int>, const std::vector<char>&, Rng&) const override { return {}; }
};

class GenuineAllOrdered final : public GenuineRule {  // 모든 순서쌍 (a,b)와 (b,a) 모두
public:
    std::vector<int> select(int enrolled, std::vector<int> candidates, const std::vector<char>& isEnrolled,
                            Rng& rng) const override;
};

class GenuineAllUnordered final : public GenuineRule {  // 같은 쌍은 한 번만 (i<j)
public:
    std::vector<int> select(int enrolled, std::vector<int> candidates, const std::vector<char>& isEnrolled,
                            Rng& rng) const override;
};

class GenuineRandom final : public GenuineRule {  // 등록 영상마다 무작위 k개
public:
    explicit GenuineRandom(int k) : m_k(k) {}
    std::vector<int> select(int enrolled, std::vector<int> candidates, const std::vector<char>& isEnrolled,
                            Rng& rng) const override;

private:
    int m_k;
};

// ================================================================== 타인 비교 규칙
// 등록 영상 하나와 비교할 다른 손가락의 영상을 고른다.
class ImpostorRule {
public:
    virtual ~ImpostorRule() = default;
    virtual std::vector<int> select(const Database& db, int enrolled, Rng& rng) const = 0;
    static std::unique_ptr<ImpostorRule> create(const PlanRules& rules);

protected:
    // [protected] 파생 클래스들이 함께 쓰는 도구 함수: 다른 손가락의 모든 영상
    static std::vector<int> otherSubjects(const Database& db, int enrolled);
};

class ImpostorNone final : public ImpostorRule {
public:
    std::vector<int> select(const Database&, int, Rng&) const override { return {}; }
};

class ImpostorAll final : public ImpostorRule {  // 다른 손가락의 모든 영상
public:
    std::vector<int> select(const Database& db, int enrolled, Rng& rng) const override;
};

// 지정 순번의 영상끼리만 (순번 0 = 각 손가락의 첫 영상). 등록 영상 자신도 그 순번이어야 한다.
class ImpostorSelectedImpression final : public ImpostorRule {
public:
    explicit ImpostorSelectedImpression(int index) : m_index(index) {}
    std::vector<int> select(const Database& db, int enrolled, Rng& rng) const override;

private:
    int pick(const Database& db, const std::string& subject) const;  // 그 손가락에서 해당 순번 영상 (없으면 -1)
    int m_index;
};

class ImpostorRandom final : public ImpostorRule {  // 다른 손가락 영상 중 무작위 k개
public:
    explicit ImpostorRandom(int k) : m_k(k) {}
    std::vector<int> select(const Database& db, int enrolled, Rng& rng) const override;

private:
    int m_k;
};

}  // namespace fpe

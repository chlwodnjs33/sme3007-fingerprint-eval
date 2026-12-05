// 시험 계획: 어떤 영상을 등록하고, 어떤 쌍을 비교하며, 어떤 (무작위) 순서로 실행하는지.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "eval/Database.h"
#include "eval/Rng.h"

namespace fpe {

// 비교 한 번: 등록 템플릿(enroll) vs 인식 템플릿(probe)
struct Comparison {
    int enroll = -1;  // 영상 번호 (KISA_Enroll로 템플릿 생성)
    int probe = -1;   // 영상 번호 (KISA_Attempt로 템플릿 생성)
    bool genuine = false;  // 같은 손가락이면 본인 비교
};

struct Plan {
    std::vector<int> enrollSamples;       // 등록 템플릿을 만들 영상 (실행 순서)
    std::vector<int> probeSamples;        // 인식 템플릿을 만들 영상 (실행 순서)
    std::vector<Comparison> comparisons;  // 비교 목록 (실행 순서)
    std::string source;                   // "generated" 또는 "loaded: <파일>"
    uint64_t seed = 0;
    std::string rulesText;                // 리포트에 적는 규칙 설명
    size_t excludedIdentical = 0;         // 두 영상 내용이 같아서 뺀 비교 수

    size_t genuineCount() const;
    size_t impostorCount() const;

    // comparisons에 필요한 템플릿 목록(enrollSamples, probeSamples)을 다시 만든다. shuffle이면 순서를 섞는다.
    void collectTemplates(size_t sampleCount, bool shuffle, Rng& rng);

    // 부분 평가: 실행 순서로 first..last번째(1부터) 비교만 남기고, 템플릿도 그 비교에 필요한 것만 남긴다.
    Plan slice(size_t first, size_t last, size_t sampleCount) const;
};

// 시험 규칙 (명세: 등록용 지문 / 본인 비교 / 타인 비교 결정 규칙 선택)
struct PlanRules {
    enum class Enroll { All, FirstPerSubject, Indices, RandomPerSubject };
    enum class Genuine { None, AllOrdered, AllUnordered, RandomPerEnroll };
    enum class Impostor { None, All, FirstSample, SelectedIndex, RandomPerEnroll };

    Enroll enroll = Enroll::All;
    std::vector<int> enrollIndices{1};  // Enroll::Indices 의 순번 목록
    int enrollRandomK = 1;

    Genuine genuine = Genuine::AllOrdered;
    int genuineRandomK = 3;

    Impostor impostor = Impostor::All;
    int impostorIndex = 1;  // Impostor::SelectedIndex 의 순번
    int impostorRandomK = 10;
    bool impostorSymmetric = false;  // (a,b)를 비교하면 (b,a)는 생략 (둘 다 등록된 경우)

    static constexpr uint64_t kDefaultSeed = 20261118;  // [static constexpr 멤버] 모든 객체가 함께 쓰는 기본 seed

    bool shuffleOrder = true;  // 실행 순서를 섞어 알고리즘이 호출 순서로 본인/타인을 짐작하지 못하게 한다
    uint64_t seed = kDefaultSeed;

    std::string describe() const;  // 리포트용 설명

    // 화면에서 고를 수 있는 규칙 묶음
    enum class Preset { FvcProtocol, AllPairs, KnbtcLike, Custom };
    static PlanRules preset(Preset p);
};

}  // namespace fpe

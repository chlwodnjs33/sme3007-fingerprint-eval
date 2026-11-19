// 재현 가능한 난수 발생기 (SplitMix64).
//
// std::shuffle 과 표준 분포 함수는 컴파일러(표준 라이브러리)마다 결과가 달라질 수 있다.
// 같은 seed로 언제 어디서나 같은 "무작위" 시험 계획이 나오도록 직접 구현한다.
#pragma once
#include <cstdint>
#include <utility>
#include <vector>

namespace fpe {

class Rng {
public:
    explicit Rng(uint64_t seed) : m_state(seed) {}  // [explicit] 정수가 Rng로 몰래 변환되지 않게 한다

    uint64_t next();             // 64비트 난수
    uint64_t below(uint64_t n);  // [0, n) 범위의 균등 난수

    // [멤버 함수 템플릿] 어떤 자료형의 vector든 섞을 수 있다 (Fisher-Yates)
    template <typename T>
    void shuffle(std::vector<T>& items) {
        for (size_t i = items.size(); i > 1; --i) std::swap(items[i - 1], items[static_cast<size_t>(below(i))]);
    }

    // 무작위로 k개만 남기고 원래 순서(오름차순)로 정렬한다. ("무작위 k개" 규칙에 사용)
    void keepRandom(std::vector<int>& items, int k);

private:
    uint64_t m_state;
};

}  // namespace fpe

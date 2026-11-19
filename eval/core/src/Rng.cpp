#include "eval/Rng.h"

#include <algorithm>

namespace fpe {

uint64_t Rng::next() {
    uint64_t z = (m_state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

uint64_t Rng::below(uint64_t n) {
    if (n <= 1) return 0;
    // 나머지 연산의 치우침을 없애기 위해 n의 배수 범위를 넘는 값은 다시 뽑는다
    const uint64_t limit = UINT64_MAX - UINT64_MAX % n;
    uint64_t r;
    do r = next();
    while (r >= limit);
    return r % n;
}

void Rng::keepRandom(std::vector<int>& items, int k) {
    shuffle(items);
    items.resize(std::min<size_t>(items.size(), static_cast<size_t>(std::max(0, k))));
    std::sort(items.begin(), items.end());
}

}  // namespace fpe

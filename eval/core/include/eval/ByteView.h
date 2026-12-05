// 길이와 함께 보내는 바이트 묶음 (영상, 템플릿). 데이터를 복사하지 않고 가리키기만 한다.
// 평가 프로그램 ↔ AlgoHost 통신 규약(Protocol.h)의 메시지 칸 하나.
#pragma once
#include <cstdint>

namespace fpe::proto {

struct ByteView {
    const uint8_t* data = nullptr;
    uint32_t size = 0;
};

}  // namespace fpe::proto

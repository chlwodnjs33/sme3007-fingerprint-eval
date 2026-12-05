// 통신 메시지 쓰기 (평가 프로그램 ↔ AlgoHost). 모든 정수는 리틀 엔디언.
// 32비트 호스트와 64비트 평가 프로그램이 함께 쓰므로 헤더만으로 이루어져 있다.
//
// [연산자 오버로딩] 메시지를 스트림처럼 쓴다.   MessageWriter w;  w << ret << score << message;
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "eval/ByteView.h"

namespace fpe::proto {

class MessageWriter {
public:
    MessageWriter& operator<<(uint8_t v) { return append(&v, 1); }
    MessageWriter& operator<<(uint32_t v) { return append(&v, 4); }
    MessageWriter& operator<<(int32_t v) { return append(&v, 4); }
    MessageWriter& operator<<(double v) { return append(&v, 8); }
    MessageWriter& operator<<(ByteView b) {
        *this << b.size;
        return append(b.data, b.size);
    }
    MessageWriter& operator<<(const std::string& s) {
        return *this << ByteView{reinterpret_cast<const uint8_t*>(s.data()), static_cast<uint32_t>(s.size())};
    }

    const std::vector<uint8_t>& bytes() const { return m_bytes; }

private:
    MessageWriter& append(const void* p, size_t n) {
        const auto* c = static_cast<const uint8_t*>(p);
        m_bytes.insert(m_bytes.end(), c, c + n);
        return *this;
    }
    std::vector<uint8_t> m_bytes;
};

}  // namespace fpe::proto

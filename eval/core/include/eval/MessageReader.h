// 통신 메시지 읽기 (평가 프로그램 ↔ AlgoHost). 모든 정수는 리틀 엔디언.
// 내용이 모자라면 실패 상태가 되고 이후 값은 0이 된다. 마지막에 한 번만 확인하면 된다.
//
// [연산자 오버로딩] 메시지를 스트림처럼 읽는다.   MessageReader r(data, n);  r >> ret >> score;  if (!r) { 형식 오류 }
#pragma once
#include <cstdint>
#include <cstring>
#include <string>

#include "eval/ByteView.h"

namespace fpe::proto {

class MessageReader {
public:
    MessageReader(const uint8_t* data, size_t size) : m_data(data), m_size(size) {}

    // [형 변환 연산자 오버로딩] if (reader) 처럼 성공 여부를 bool로 쓸 수 있다
    explicit operator bool() const { return m_ok; }

    MessageReader& operator>>(uint8_t& v) { return take(&v, 1); }
    MessageReader& operator>>(uint32_t& v) { return take(&v, 4); }
    MessageReader& operator>>(int32_t& v) { return take(&v, 4); }
    MessageReader& operator>>(double& v) { return take(&v, 8); }
    MessageReader& operator>>(ByteView& b) {  // 버퍼 안을 가리키는 뷰 (버퍼가 살아 있는 동안 유효)
        *this >> b.size;
        if (!m_ok || b.size > m_size - m_pos) {
            m_ok = false;
            b = ByteView{};
            return *this;
        }
        b.data = m_data + m_pos;
        m_pos += b.size;
        return *this;
    }
    MessageReader& operator>>(std::string& s) {
        ByteView b;
        *this >> b;
        s = b.data ? std::string(reinterpret_cast<const char*>(b.data), b.size) : std::string();
        return *this;
    }

private:
    MessageReader& take(void* out, size_t n) {
        if (!m_ok || n > m_size - m_pos) {
            m_ok = false;
            std::memset(out, 0, n);
            return *this;
        }
        std::memcpy(out, m_data + m_pos, n);
        m_pos += n;
        return *this;
    }
    const uint8_t* m_data;
    size_t m_size, m_pos = 0;
    bool m_ok = true;
};

}  // namespace fpe::proto

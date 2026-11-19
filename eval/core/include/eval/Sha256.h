// SHA-256 해시 (FIPS 180-4). DLL 파일 식별, 같은 내용의 영상 찾기에 쓴다.
//
// 사용법:  Sha256 h;  h.update(data, n);  std::string hex = h.hexDigest();
//          또는 Sha256::ofFile(path)
#pragma once
#include <cstdint>
#include <string>

#include "eval/Util.h"

namespace fpe {

class Sha256 {
public:
    Sha256();
    void update(const void* data, size_t size);
    std::string hexDigest();  // 소문자 16진수 64글자. 호출 후에는 다시 쓰지 않는다.

    // [static 멤버 함수] 객체 없이 바로 호출할 수 있는 편의 함수
    static std::string ofData(const void* data, size_t size);
    static std::string ofFile(const fs::path& path);  // 읽을 수 없으면 빈 문자열

private:
    void processBlock(const uint8_t* block);  // 64바이트 블록 하나 처리

    uint32_t m_state[8];
    uint8_t m_buffer[64];
    size_t m_used = 0;    // m_buffer에 모인 바이트 수
    uint64_t m_bits = 0;  // 지금까지 넣은 전체 비트 수
};

}  // namespace fpe

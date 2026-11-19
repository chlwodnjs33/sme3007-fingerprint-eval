// 끝 바로 뒤에 접근 금지 영역(64KB)이 붙은 메모리 버퍼.
// 알고리즘이 버퍼 끝을 넘어 읽거나 쓰면 즉시 접근 위반 예외가 나므로, 몰래 메모리를 망가뜨리는 대신
// "어느 버퍼를 넘었는지" 정확히 보고할 수 있다.
#pragma once
#include <cstddef>
#include <cstdint>

class GuardedBuffer {
public:
    GuardedBuffer() = default;
    ~GuardedBuffer() { release(); }
    GuardedBuffer(const GuardedBuffer&) = delete;  // 가상 메모리를 소유하므로 복사 금지
    GuardedBuffer& operator=(const GuardedBuffer&) = delete;

    bool allocate(size_t size);  // 크기가 바뀌면 다시 할당
    void release();

    uint8_t* data() const { return m_data; }
    size_t size() const { return m_size; }
    bool isGuardAddress(const void* address) const;  // 이 주소가 보호 영역 안인지

private:
    static constexpr size_t kGuardPages = 16;  // 16쪽 = 64KB: 건너뛰며 넘어가는 접근도 잡는다

    uint8_t* m_base = nullptr;   // 할당한 전체 영역
    uint8_t* m_data = nullptr;   // 사용 영역 (보호 영역 바로 앞에 끝나도록 배치)
    uint8_t* m_guard = nullptr;  // 보호 영역 시작
    size_t m_size = 0, m_guardBytes = 0;
};

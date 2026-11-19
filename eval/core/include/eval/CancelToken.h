// 여러 스레드가 함께 보는 "중단" 신호 (Win32 수동 리셋 이벤트를 감싼 클래스).
// 중단을 누르면 통신 대기 중인 워커가 즉시 깨어나 알고리즘 프로세스를 종료한다.
#pragma once

namespace fpe {

class CancelToken {
public:
    CancelToken();   // [생성자] 이벤트 핸들을 만든다
    ~CancelToken();  // [소멸자] 핸들을 닫는다 (자원 해제를 객체 수명에 맡김)

    // [delete 함수] 핸들을 가진 객체를 복사하면 두 객체가 같은 핸들을 닫게 되므로 복사를 금지한다
    CancelToken(const CancelToken&) = delete;
    CancelToken& operator=(const CancelToken&) = delete;

    void cancel();
    void reset();
    bool cancelled() const;
    void* handle() const { return m_event; }  // WaitForMultipleObjects에 넣을 HANDLE

private:
    void* m_event = nullptr;  // HANDLE (windows.h를 헤더에 넣지 않기 위해 void*)
};

}  // namespace fpe

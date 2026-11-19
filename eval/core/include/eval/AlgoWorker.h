// 알고리즘 격리 실행 프로세스(AlgoHost) 하나와 그 프로세스에 보내는 요청/응답 처리.
//
// 알고리즘 DLL을 평가 프로그램 안에서 직접 부르면, DLL이 죽을 때 평가 프로그램도 같이 죽는다.
// 그래서 DLL은 별도 프로세스(AlgoHost32/64.exe)에서 실행하고, 이 클래스가 파이프로 일을 시킨다.
// 응답이 늦으면(TIMEOUT) 또는 프로세스가 죽으면(CRASH) 프로세스를 정리하고, 다음 호출 때 새로 띄운다.
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "eval/CallRecord.h"
#include "eval/CancelToken.h"
#include "eval/Image.h"
#include "eval/Protocol.h"

namespace fpe {

class HostConnection;  // [전방 선언] Win32 핸들을 다루는 내부 클래스 (AlgoWorker.cpp에 정의)

class AlgoWorker {
public:
    AlgoWorker(fs::path hostExe, fs::path dll, int id, const CancelToken* cancel);
    ~AlgoWorker();
    AlgoWorker(const AlgoWorker&) = delete;  // 프로세스는 복사할 수 없다
    AlgoWorker& operator=(const AlgoWorker&) = delete;

    // 호스트 프로세스를 띄우고 DLL을 로드한다. 실패하면 AlgorithmError. 충돌 후 다시 불러도 된다.
    void start(int loadTimeoutMs = 30000);
    bool running() const;
    void kill();      // 즉시 강제 종료
    void shutdown();  // 종료 요청 후, 끝나지 않으면 강제 종료

    int id() const { return m_id; }
    const std::string& hostInfo() const { return m_hostInfo; }
    int restarts() const { return m_restarts; }

    // KISA_Enroll / KISA_Attempt 호출. 결과를 record에 채우고, 성공이면 템플릿을 돌려준다.
    std::vector<uint8_t> extract(bool enroll, int iType, const GrayImage& image, int timeoutMs, ExtractRecord& record);
    // KISA_Compare 호출. 결과를 record에 채운다.
    void compare(const std::vector<uint8_t>& enrollTemplate, const std::vector<uint8_t>& attemptTemplate, int timeoutMs,
                 CompareRecord& record);

    // DLL 비트 수에 맞는 AlgoHost32.exe / AlgoHost64.exe 위치 (실행 파일 옆, 또는 FPEVAL_HOST_DIR).
    // 없으면 AlgorithmError.
    static fs::path findHostExecutable(int pointerBits);

private:
    struct Reply {
        bool received = false;  // 통신이 정상적으로 끝났는지
        proto::HostStatus hostStatus = proto::HostStatus::Ok;
        std::vector<uint8_t> payload;
    };
    // 요청 하나를 보내고 응답 전체를 받는다. 통신 실패(시간 초과, 충돌, 중단)는 record에 기록하고
    // 프로세스를 정리한다.
    Reply transact(proto::Request type, const std::vector<uint8_t>& request, int timeoutMs, CallRecord& record);
    // 호스트가 예외(충돌) 또는 거부로 답했는지 확인한다. 정상 응답이면 true.
    bool checkHostStatus(const Reply& reply, proto::MessageReader& in, CallRecord& record);

    std::unique_ptr<HostConnection> m_host;
    fs::path m_hostExe, m_dll;
    int m_id;
    const CancelToken* m_cancel;
    std::string m_hostInfo;
    int m_restarts = -1;  // 첫 start()는 재시작으로 세지 않는다

    static std::atomic<unsigned> s_pipeCounter;  // [static 멤버 변수] 모든 워커가 공유하는 파이프 이름 번호
};

}  // namespace fpe

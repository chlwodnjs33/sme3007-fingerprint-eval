// AlgoHost의 본체: 평가 프로그램의 요청을 받아 알고리즘 DLL 함수를 안전하게 호출하고 결과를 돌려준다.
//
// 요청마다 하는 일
//   Hello   : DLL을 로드하고 KISA_Enroll / KISA_Attempt / KISA_Compare 를 찾는다
//   Extract : 영상을 보호 버퍼에 넣고 KISA_Enroll 또는 KISA_Attempt 호출, 출력 검사
//   Compare : 두 템플릿을 보호 버퍼에 넣고 KISA_Compare 호출, 점수 검사
// 알고리즘이 예외를 일으키면 내용을 보고하고 프로세스를 끝낸다 (상태를 더 이상 믿을 수 없으므로).
// 평가 프로그램이 새 호스트를 띄워 이어서 진행한다.
#pragma once
#include <string>

#include "GuardedBuffer.h"
#include "PipeChannel.h"

class AlgorithmHost {
public:
    explicit AlgorithmHost(PipeChannel& channel) : m_channel(channel) {}
    ~AlgorithmHost();
    AlgorithmHost(const AlgorithmHost&) = delete;
    AlgorithmHost& operator=(const AlgorithmHost&) = delete;

    int run();  // 종료 요청이나 연결 끊김까지 요청을 처리한다

private:
    void handleHello(fpe::proto::MessageReader& in);
    void handleExtract(fpe::proto::MessageReader& in);
    void handleCompare(fpe::proto::MessageReader& in);
    void reject() { m_channel.send(fpe::proto::HostStatus::BadRequest, {}); }

    // 내보낸 함수 찾기: 이름 그대로, 또는 __stdcall 장식 이름(_Name@N, Name@N)
    void* findExport(const char* name, int argumentBytes, bool* decorated) const;
    // 예외 내용을 보고하고 프로세스를 끝낸다. outputs/inputs: 넘친 버퍼를 알아내기 위한 목록
    [[noreturn]] void reportFaultAndExit(const GuardedBuffer* outputs[], int outputCount, const GuardedBuffer* inputs[],
                                         int inputCount);

    PipeChannel& m_channel;
    void* m_module = nullptr;  // HMODULE
    void* m_enroll = nullptr;
    void* m_attempt = nullptr;
    void* m_compare = nullptr;
    bool m_stdcall = false;  // x86 __stdcall 장식 이름으로 찾았는지

    // 알고리즘에 넘기는 버퍼들 (끝에 보호 영역)
    GuardedBuffer m_image, m_template, m_extractMessage;           // 추출용
    GuardedBuffer m_enrollTemplate, m_attemptTemplate, m_compareMessage;  // 비교용
};

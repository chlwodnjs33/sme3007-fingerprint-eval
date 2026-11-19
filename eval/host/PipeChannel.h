// 호스트 쪽 파이프 연결: 평가 프로그램이 만든 이름 있는 파이프에 연결해 요청을 읽고 응답을 쓴다.
#pragma once
#include <string>
#include <vector>

#include "eval/Protocol.h"

class PipeChannel {
public:
    PipeChannel() = default;
    ~PipeChannel();
    PipeChannel(const PipeChannel&) = delete;
    PipeChannel& operator=(const PipeChannel&) = delete;

    bool connect(const std::wstring& pipeName);  // 평가 프로그램이 기다리는 파이프에 연결
    bool read(void* buffer, size_t size);         // 정확히 size 바이트를 읽는다
    bool write(const void* buffer, size_t size);
    bool send(fpe::proto::HostStatus status, const std::vector<uint8_t>& payload);  // 응답 머리말 + 내용
    void flush();

private:
    void* m_pipe = nullptr;  // HANDLE
};

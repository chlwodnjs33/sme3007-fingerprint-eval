#include "PipeChannel.h"

#include <windows.h>

namespace proto = fpe::proto;

PipeChannel::~PipeChannel() {
    if (m_pipe && m_pipe != INVALID_HANDLE_VALUE) CloseHandle(m_pipe);
}

bool PipeChannel::connect(const std::wstring& pipeName) {
    for (int tries = 0; tries < 200; ++tries) {
        HANDLE h = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            m_pipe = h;
            return true;
        }
        if (GetLastError() == ERROR_PIPE_BUSY) WaitNamedPipeW(pipeName.c_str(), 100);
        else Sleep(10);
    }
    return false;
}

bool PipeChannel::read(void* buffer, size_t size) {
    auto* p = static_cast<uint8_t*>(buffer);
    while (size > 0) {
        DWORD got = 0;
        const DWORD chunk = static_cast<DWORD>(size > (1u << 30) ? (1u << 30) : size);
        if (!ReadFile(m_pipe, p, chunk, &got, nullptr) || got == 0) return false;
        p += got;
        size -= got;
    }
    return true;
}

bool PipeChannel::write(const void* buffer, size_t size) {
    const auto* p = static_cast<const uint8_t*>(buffer);
    while (size > 0) {
        DWORD put = 0;
        const DWORD chunk = static_cast<DWORD>(size > (1u << 30) ? (1u << 30) : size);
        if (!WriteFile(m_pipe, p, chunk, &put, nullptr) || put == 0) return false;
        p += put;
        size -= put;
    }
    return true;
}

bool PipeChannel::send(proto::HostStatus status, const std::vector<uint8_t>& payload) {
    const proto::Header header{proto::kResponseMagic, static_cast<uint32_t>(status), static_cast<uint32_t>(payload.size())};
    return write(&header, sizeof header) && (payload.empty() || write(payload.data(), payload.size()));
}

void PipeChannel::flush() { FlushFileBuffers(m_pipe); }

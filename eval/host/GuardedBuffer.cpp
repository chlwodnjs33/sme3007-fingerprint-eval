#include "GuardedBuffer.h"

#include <windows.h>

bool GuardedBuffer::allocate(size_t size) {
    release();
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    const size_t page = info.dwPageSize;
    const size_t dataPages = (size + page - 1) / page + (size == 0 ? 1 : 0);
    m_guardBytes = kGuardPages * page;
    const size_t total = dataPages * page + m_guardBytes;
    m_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, total, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!m_base) return false;
    m_guard = m_base + dataPages * page;
    DWORD oldProtect = 0;
    if (!VirtualProtect(m_guard, m_guardBytes, PAGE_NOACCESS, &oldProtect)) return false;
    m_size = size;
    m_data = m_guard - size;  // 데이터의 마지막 바이트 바로 뒤가 보호 영역
    return true;
}

void GuardedBuffer::release() {
    if (m_base) VirtualFree(m_base, 0, MEM_RELEASE);
    m_base = m_data = m_guard = nullptr;
    m_size = 0;
}

bool GuardedBuffer::isGuardAddress(const void* address) const {
    const auto a = reinterpret_cast<uintptr_t>(address), g = reinterpret_cast<uintptr_t>(m_guard);
    return m_guard && a >= g && a < g + m_guardBytes;
}

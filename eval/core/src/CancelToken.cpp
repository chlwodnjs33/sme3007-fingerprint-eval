#include "eval/CancelToken.h"

#include <windows.h>

namespace fpe {

CancelToken::CancelToken() : m_event(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}

CancelToken::~CancelToken() {
    if (m_event) CloseHandle(m_event);
}

void CancelToken::cancel() { SetEvent(m_event); }
void CancelToken::reset() { ResetEvent(m_event); }
bool CancelToken::cancelled() const { return WaitForSingleObject(m_event, 0) == WAIT_OBJECT_0; }

}  // namespace fpe

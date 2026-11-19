#include "SafeCall.h"

#include <windows.h>

namespace {
FaultInfo g_fault;  // 예외 필터가 채운다

// 예외가 났을 때 운영체제가 부르는 필터: 정보를 기록하고 __except 블록으로 넘어가게 한다
int recordFault(EXCEPTION_POINTERS* info) {
    const EXCEPTION_RECORD* record = info->ExceptionRecord;
    g_fault.code = record->ExceptionCode;
    g_fault.address = nullptr;
    g_fault.write = false;
    if ((record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || record->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) &&
        record->NumberParameters >= 2) {
        g_fault.write = record->ExceptionInformation[0] == 1;
        g_fault.address = reinterpret_cast<const void*>(record->ExceptionInformation[1]);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
}  // namespace

const FaultInfo& lastFault() { return g_fault; }

bool safeExtract(void* function, bool stdcall, int iType, unsigned char* image, unsigned char* tpl, int* size, int* code,
                 char* message, int* ret) {
    __try {
        *ret = stdcall ? reinterpret_cast<KisaExtractStdcall>(function)(iType, image, tpl, size, code, message)
                       : reinterpret_cast<KisaExtractCdecl>(function)(iType, image, tpl, size, code, message);
        return true;
    } __except (recordFault(GetExceptionInformation())) {
        return false;
    }
}

bool safeCompare(void* function, bool stdcall, unsigned char* enrollTpl, unsigned char* attemptTpl, double* score, int* code,
                 char* message, int* ret) {
    __try {
        *ret = stdcall ? reinterpret_cast<KisaCompareStdcall>(function)(enrollTpl, attemptTpl, score, code, message)
                       : reinterpret_cast<KisaCompareCdecl>(function)(enrollTpl, attemptTpl, score, code, message);
        return true;
    } __except (recordFault(GetExceptionInformation())) {
        return false;
    }
}

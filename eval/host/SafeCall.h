// 알고리즘 함수를 Windows 구조적 예외 처리(SEH, __try/__except) 안에서 호출한다.
//
// C++ try/catch는 C++ throw만 잡지만, 알고리즘의 메모리 접근 위반·0으로 나누기 같은 하드웨어 예외는
// SEH로만 잡을 수 있다. __try를 쓰는 함수 안에는 소멸자가 있는 C++ 객체를 둘 수 없으므로 이 파일에
// 따로 모아 두었다.
#pragma once
#include <cstdint>

// KISA 함수 형태 (호출 규약 두 가지)
using KisaExtractCdecl = int(__cdecl*)(int, unsigned char*, unsigned char*, int*, int*, char*);
using KisaCompareCdecl = int(__cdecl*)(unsigned char*, unsigned char*, double*, int*, char*);
using KisaExtractStdcall = int(__stdcall*)(int, unsigned char*, unsigned char*, int*, int*, char*);
using KisaCompareStdcall = int(__stdcall*)(unsigned char*, unsigned char*, double*, int*, char*);

// 마지막으로 잡은 예외의 정보
struct FaultInfo {
    unsigned long code = 0;         // 예외 코드 (예: 0xC0000005 접근 위반)
    const void* address = nullptr;  // 접근 위반이면 접근한 주소
    bool write = false;             // 쓰기 접근이었는지
};
const FaultInfo& lastFault();

// 예외 없이 끝나면 true (반환값은 *ret), 예외가 나면 false
bool safeExtract(void* function, bool stdcall, int iType, unsigned char* image, unsigned char* tpl, int* size, int* code,
                 char* message, int* ret);
bool safeCompare(void* function, bool stdcall, unsigned char* enrollTpl, unsigned char* attemptTpl, double* score, int* code,
                 char* message, int* ret);

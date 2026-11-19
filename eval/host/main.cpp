// AlgoHost: 평가 프로그램이 지문인식 DLL을 격리해서 실행하기 위해 띄우는 프로세스.
//
//   AlgoHost32.exe / AlgoHost64.exe --pipe <파이프 이름>
//
// 평가 프로그램은 병렬 워커마다 호스트를 하나씩 띄우고 파이프로 일을 시킨다. 알고리즘이 죽거나 멈춰도
// 이 프로세스만 끝나고 평가 프로그램은 계속 진행한다.
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "AlgorithmHost.h"

int wmain(int argc, wchar_t** argv) {
    // 무인 평가가 멈추지 않도록 Windows 오류/충돌 대화상자를 띄우지 않는다
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

    std::wstring pipeName;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::wstring(argv[i]) == L"--pipe") pipeName = argv[i + 1];
    if (pipeName.empty()) {
        std::fprintf(stderr, "usage: AlgoHost --pipe <name>\n");
        return 2;
    }

    PipeChannel channel;
    if (!channel.connect(pipeName)) return 3;
    AlgorithmHost host(channel);
    return host.run();
}

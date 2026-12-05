#include "eval/KoreanMessageTranslator.h"

#include "eval/CallRecord.h"

namespace fpe {

const KoreanMessageTranslator& KoreanMessageTranslator::instance() {
    static const KoreanMessageTranslator s_instance;  // [static 지역 객체] 처음 부를 때 한 번만 만들어진다
    return s_instance;
}

KoreanMessageTranslator::KoreanMessageTranslator() {
    // ---- 이벤트 로그 문장 (Evaluation.cpp)
    addRule(R"(^algorithm (.+) \((\d+)-bit, sha256 ([0-9a-f]+)\)$)", "알고리즘 $1 ($2비트, SHA-256 $3)");
    addRule(R"(^database (.+?): (\d+ images.*)$)", "테스트 DB $1: $2");
    addRule(R"(^plan (.+) -> (\d+) genuine, (\d+) impostor comparisons$)", "시험 계획 $1 → 본인 비교 $2회, 타인 비교 $3회");
    addRule(R"(^worker (\d+) ready: )", "프로세스 $1 준비: ");
    addRule(R"(^worker (\d+) restarted$)", "프로세스 $1 다시 시작");
    addRule(R"(^worker (\d+) cannot start: )", "프로세스 $1 시작 실패: ");
    addRule(R"(^extraction: (\d+) enroll \+ (\d+) attempt templates, (\d+) workers$)",
            "템플릿 추출 시작: 등록 $1개 + 인식 $2개, 프로세스 $3개");
    addRule(R"(^comparison: (\d+) comparisons$)", "비교 시작: $1회");
    addRule(R"(^evaluation finished after ([\d.]+) s \((\d+) worker restarts\)$)", "평가 완료: $1초 (프로세스 재시작 $2회)");
    addRule(R"(^evaluation cancelled after ([\d.]+) s \((\d+) worker restarts\)$)", "평가 중단: $1초 (프로세스 재시작 $2회)");
    addRule(R"(^retry of (.+): (.+) differs from the original run, so nothing is reused and every call is executed again$)",
            "재수행 $1: 원래 평가와 $2이(가) 달라 이전 결과를 쓰지 않고 모든 호출을 다시 실행합니다");
    addRule(R"(^retry of (.+) \(re-executing: (.+)\)$)", "재수행 $1 (다시 실행할 상태: $2)");
    addRule(R"(unfinished calls only)", "끝나지 않은 호출만");
    addRule(R"(algorithm DLL \(SHA-256\))", "알고리즘 DLL(SHA-256)");

    // ---- 호스트 정보
    addRule(R"((\d+)-bit host)", "$1비트 호스트");
    addRule(R"(exports: undecorated \(cdecl\))", "함수 이름: 장식 없음(cdecl)");
    addRule(R"(exports: decorated __stdcall)", "함수 이름: __stdcall 장식");

    // ---- 센서 설명 (SensorProfile)
    addRule(R"(\(optical, (\d+) dpi\))", "(광학식, $1 dpi)");
    addRule(R"(\(capacitive, (\d+) dpi\))", "(정전식, $1 dpi)");

    // ---- DB 요약 (Database::summary)
    addRule(R"((\d+) images, (\d+) subjects x (\d+) impressions)", "영상 $1장 (손가락 $2개 × $3장)");
    addRule(R"((\d+) images, (\d+) subjects \((.+) impressions\))", "영상 $1장 (손가락 $2개, 손가락 수×영상 수 $3)");

    // ---- 호출 판단 근거 (AlgoWorker.cpp, Evaluation.cpp, 호스트)
    addRule(R"(no result within (\d+) ms; process killed)", "$1 ms 안에 결과가 없어 프로세스를 강제 종료");
    addRule(R"(cancelled by user)", "사용자가 중단");
    addRule(R"(algorithm host is not running)", "알고리즘 프로세스가 실행 중이 아님");
    addRule(R"(communication with the algorithm host failed)", "알고리즘 프로세스와 통신 실패");
    addRule(R"(host rejected the request)", "호스트가 요청을 거부");
    addRule(R"(malformed response)", "응답 형식 오류");
    addRule(R"(algorithm host could not be started)", "알고리즘 프로세스를 시작할 수 없음");
    addRule(R"(no enrollment template \((\w+)\))", "등록 템플릿 없음 ($1)");
    addRule(R"(no attempt template \((\w+)\))", "인식 템플릿 없음 ($1)");
    addRule(R"(image is (\d+)x(\d+), sensor expects (\d+)x(\d+))", "영상 크기 $1×$2 (센서 크기는 $3×$4)");
    addRule(R"(score ([\d.]+) has more than 3 decimals \(treated as comparison rejection\))", "점수 $1: 소수 넷째 자리 이상 (비교 거부로 처리)");
    addRule(R"(wrote template bytes beyond the reported size)", "알린 크기보다 템플릿을 더 많이 씀");
    addRule(R"(reported template size invalid \(<=0 or >=1,000,000\))", "템플릿 크기가 잘못됨 (0 이하 또는 1,000,000 이상)");
    addRule(R"(return value is neither 1 \(success\) nor <=0 \(failure\))", "반환값이 1(성공)도 0 이하(실패)도 아님");
    addRule(R"(error message not NUL-terminated within 256 bytes)", "오류 메시지가 256바이트 안에서 끝나지 않음");
    addRule(R"(score is NaN or outside \[0,1\])", "점수가 NaN이거나 [0, 1] 밖");
    addRule(R"(score has more than 3 decimal places)", "점수가 소수 넷째 자리 이상");
    addRule(R"(algorithm modified its input buffer)", "알고리즘이 입력 버퍼를 바꿈");
    addRule(R"(wrote past the end of an output buffer: )", "출력 버퍼 끝을 넘어 씀: ");
    addRule(R"(read past the end of an input buffer: )", "입력 버퍼 끝을 넘어 읽음: ");
    addRule(R"(access violation \(write at (\w+)\))", "접근 위반 (주소 $1에 쓰기)");
    addRule(R"(access violation \(read at (\w+)\))", "접근 위반 (주소 $1 읽기)");
    addRule(R"(process terminated: )", "프로세스 비정상 종료: ");
    addRule(R"(process exited unexpectedly \(exit code (\d+) / (0x[0-9A-Fa-f]+)\))", "프로세스가 예기치 않게 종료 (종료 코드 $1 / $2)");
    addRule(R"(fail-fast / stack buffer overrun)", "즉시 종료 / 스택 버퍼 넘침");
    addRule(R"(abort\(\) or fault report \(exit code 3\))", "abort() 또는 오류 보고 (종료 코드 3)");
    addRule(R"(access violation)", "접근 위반");
    addRule(R"(stack overflow)", "스택 넘침");
    addRule(R"(heap corruption)", "힙 손상");
    addRule(R"(uncaught C\+\+ exception)", "처리되지 않은 C++ 예외");
    addRule(R"(illegal instruction)", "잘못된 명령어");
    addRule(R"(integer divide by zero)", "정수를 0으로 나눔");
    addRule(R"(structured exception (0x[0-9A-Fa-f]+))", "구조적 예외 $1");

    // ---- DLL 불러오기와 호스트 시작 (AlgoWorker.cpp, 호스트)
    addRule(R"(cannot load DLL: )", "DLL을 불러올 수 없음: ");
    addRule(R"(LoadLibrary failed \(Win32 error (\d+)\))", "LoadLibrary 실패 (Win32 오류 $1)");
    addRule(R"(missing export\(s\):)", "필수 함수 없음:");
    addRule(R"(DLL load crashed the host: )", "DLL을 불러오다 호스트가 종료됨: ");
    addRule(R"(DLL load timed out \(DllMain hangs\?\))", "DLL 불러오기 시간 초과 (DllMain이 멈춘 것 같음)");
    addRule(R"(no answer from algorithm host)", "알고리즘 호스트가 응답하지 않음");
    addRule(R"(protocol error while loading the DLL)", "DLL을 불러오는 중 통신 형식 오류");
    addRule(R"(algorithm host did not connect)", "알고리즘 호스트가 연결되지 않음");
    addRule(R"(cannot send request to the algorithm host)", "알고리즘 호스트에 요청을 보낼 수 없음");
    addRule(R"(cannot start (\S+) \(Win32 error (\d+)\))", "$1을(를) 시작할 수 없음 (Win32 오류 $2)");
    addRule(R"(CreateNamedPipe failed \((\d+)\))", "파이프를 만들 수 없음 ($1)");
    addRule(R"(ConnectNamedPipe failed \((\d+)\))", "파이프에 연결할 수 없음 ($1)");
    addRule(R"((\S+) not found next to the evaluator \(needed for (\d+)-bit DLLs\))", "평가 프로그램 폴더에 $1이(가) 없음 ($2비트 DLL 실행에 필요)");

    // ---- DLL 파일 검사 (DllFile.cpp), 사전 점검 (Evaluation::preflight)
    addRule(R"(not a PE file \(missing MZ header\))", "Windows 실행 파일(PE)이 아님 (MZ 머리글 없음)");
    addRule(R"(not a PE file \(missing PE signature\))", "Windows 실행 파일(PE)이 아님 (PE 서명 없음)");
    addRule(R"(truncated PE header)", "PE 머리글이 잘림");
    addRule(R"(unsupported machine type \(only x86/x64 DLLs can be evaluated\))", "지원하지 않는 CPU 형식 (x86/x64 DLL만 평가 가능)");
    addRule(R"(^algorithm DLL not found: )", "알고리즘 DLL이 없음: ");
    addRule(R"(^DLL does not export (\S+))", "DLL에 $1 함수가 없음");
    addRule(R"(^invalid DLL: )", "사용할 수 없는 DLL: ");
    addRule(R"(^unknown image size for iType (\d+))", "iType $1의 영상 크기를 알 수 없음");
    addRule(R"(^the test plan has no comparisons$)", "시험 계획에 비교가 없음");
    addRule(R"(^number of parallel workers must be 1\.\.64$)", "병렬 프로세스 수는 1~64 사이여야 함");
    addRule(R"(^no output folder selected$)", "결과 저장 폴더가 선택되지 않음");
    addRule(R"(^(\S+) is (\d+)x(\d+) but iType (\d+) expects (\d+)x(\d+)$)", "$1의 크기 $2×$3이 iType $4의 크기 $5×$6과 다름");
    addRule(R"(^\.\.\. (\d+) more image problems$)", "… 그 밖의 영상 문제 $1건");

    // ---- 영상 읽기 (Image.cpp, ImageReader.cpp)
    addRule(R"(unsupported image format: )", "지원하지 않는 영상 형식: ");
    addRule(R"(file too small)", "파일이 너무 작음");
    addRule(R"(not a TIFF file)", "TIFF 파일이 아님");
    addRule(R"(invalid TIFF dimensions)", "TIFF 크기 정보가 잘못됨");
    addRule(R"(unsupported TIFF \(only uncompressed 8-bit grayscale\))", "지원하지 않는 TIFF (압축 없는 8비트 흑백만 가능)");
    addRule(R"(truncated TIFF strip)", "TIFF 데이터가 잘림");
    addRule(R"(not a BMP file)", "BMP 파일이 아님");
    addRule(R"(invalid BMP dimensions)", "BMP 크기 정보가 잘못됨");
    addRule(R"(compressed BMP not supported)", "압축된 BMP는 지원하지 않음");
    addRule(R"(unsupported BMP bit depth)", "지원하지 않는 BMP 색 깊이");
    addRule(R"(truncated BMP)", "BMP 데이터가 잘림");
    addRule(R"(not a binary PGM \(P5\))", "이진 PGM(P5)이 아님");
    addRule(R"(unsupported PGM header)", "지원하지 않는 PGM 머리글");
    addRule(R"(truncated PGM)", "PGM 데이터가 잘림");
    addRule(R"(RAW image needs a sensor size \(select iType\))", "RAW 영상은 센서 크기가 필요함 (iType을 고르세요)");
    addRule(R"(RAW size (\d+) bytes does not match (\d+)x(\d+))", "RAW 파일 크기 $1바이트가 $2×$3과 맞지 않음");

    // ---- DB 폴더 (Database.cpp)
    addRule(R"(^not a folder: )", "폴더가 아님: ");
    addRule(R"(^no files named <subject>_<index> \(e\.g\. 101_1\.tif\) in (.+)$)", "$1에 <손가락>_<순번> 형식(예: 101_1.tif)의 파일이 없음");
    addRule(R"(^no subject subfolders with images in (.+)$)", "$1에 영상이 든 손가락별 하위 폴더가 없음");
    addRule(R"(^no fingerprint images found \(expected .+\)$)", "지문 영상을 찾지 못함 (<손가락>_<순번>.tif 파일이나 손가락별 폴더가 필요함)");
    addRule(R"(^duplicate sample name: )", "같은 이름의 영상이 두 개 있음: ");
    addRule(R"(^<subject>_<index>$)", "<손가락>_<순번>");  // 파일명 규칙 이름 (Database::schemeName)
    addRule(R"(^folder per subject$)", "손가락별 하위 폴더");
    addRule(R"(^auto$)", "자동 판별");

    // ---- 계획 파일 (PlanFile.cpp)
    addRule(R"(unknown sample '([^']*)')", "DB에 없는 영상 '$1'");
    addRule(R"(invalid seed '([^']*)')", "잘못된 seed '$1'");
    addRule(R"(expected enroll,probe columns)", "enroll,probe 두 열이 필요함");
    addRule(R"(an image cannot be compared with itself \(([^)]*)\))", "같은 영상끼리는 비교할 수 없음 ($1)");
    addRule(R"(kind '([^']*)' contradicts the subjects)", "kind '$1'이(가) 손가락 번호와 맞지 않음");
    addRule(R"(^no comparisons in (.+)$)", "$1에 비교쌍이 없음");
    addRule(R"(^generated$)", "규칙으로 생성");  // 계획 출처 (Plan::source)
    addRule(R"(^loaded: (.+)$)", "파일에서 불러옴: $1");
    addRule(R"(^loaded run (.+)$)", "평가 결과 폴더에서 불러옴: $1");

    // ---- 지난 평가 불러오기 (RunFolder.cpp)
    addRule(R"(^not an evaluation folder \(run\.ini missing\): )", "평가 결과 폴더가 아님 (run.ini 없음): ");
    addRule(R"(^database of this run: (.+) \(select the database folder if it moved\)$)", "이 평가의 DB: $1 (DB 폴더를 옮겼다면 다시 선택하세요)");
    addRule(R"(^logs/(\w+)\.csv missing$)", "logs/$1.csv 파일이 없음");

    // ---- 파일 읽기·쓰기 (여러 곳)
    addRule(R"(cannot write (.+) \(is it open in Word\?\))", "$1에 쓸 수 없음 (Word에서 열려 있지 않은지 확인하세요)");
    addRule(R"(cannot write figures to )", "그래프 파일을 쓸 수 없음: ");
    addRule(R"(cannot create log files in )", "로그 파일을 만들 수 없음: ");
    addRule(R"(cannot render chart )", "그래프를 그릴 수 없음: ");
    addRule(R"(cannot read (\S+): )", "$1 읽기 실패: ");
    addRule(R"(cannot read file)", "파일을 읽을 수 없음");
    addRule(R"(^cannot write )", "쓸 수 없음: ");
    addRule(R"(^cannot create )", "만들 수 없음: ");
    addRule(R"(^cannot open )", "열 수 없음: ");

    // ---- 시험 규칙 설명 (PlanRules::describe, 비교쌍 목록)
    addRule(R"(\bpair list\b)", "비교쌍 목록");
    addRule(R"(enroll=all\b)", "등록=전체");
    addRule(R"(enroll=first-per-subject)", "등록=손가락별 첫 영상");
    addRule(R"(enroll=indices\(([^)]*)\))", "등록=순번 $1");
    addRule(R"(enroll=random\((\d+)/subject\))", "등록=손가락별 무작위 $1장");
    addRule(R"(genuine=none)", "본인 비교=안 함");
    addRule(R"(genuine=all-ordered)", "본인 비교=모든 순서쌍");
    addRule(R"(genuine=all-unordered)", "본인 비교=중복 제외 전체(i<j)");
    addRule(R"(genuine=random\((\d+)/enroll\))", "본인 비교=등록당 무작위 $1개");
    addRule(R"(impostor=none)", "타인 비교=안 함");
    addRule(R"(impostor=all\b)", "타인 비교=전체");
    addRule(R"(impostor=first-sample)", "타인 비교=첫 영상끼리");
    addRule(R"(impostor=index\((\d+)\))", "타인 비교=$1번 영상끼리");
    addRule(R"(impostor=random\((\d+)/enroll\))", "타인 비교=등록당 무작위 $1개");
    addRule(R"(, symmetric)", ", 대칭 중복 제외");
    addRule(R"(order=shuffled)", "순서=무작위");
    addRule(R"(order=sequential)", "순서=고정");
    addRule(R"(\bseed=(\d+))", "시드=$1");

    // ---- 상태 이름 (마지막: 위 문장 안에 남은 TIMEOUT, CRASH ... 를 바꾼다)
    for (CallStatus s : {CallStatus::Fail, CallStatus::Mismatch, CallStatus::Timeout, CallStatus::Crash, CallStatus::ReadError,
                         CallStatus::Skipped, CallStatus::Cancelled, CallStatus::HostError})
        addRule(std::string(R"(\b)") + toString(s) + R"(\b)", toKorean(s));
}

}  // namespace fpe

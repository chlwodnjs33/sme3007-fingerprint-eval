// 평가 프로그램 ↔ AlgoHost(알고리즘 격리 실행 프로세스) 통신 규약.
// 요청 하나에 응답 하나를 이름 있는 파이프(named pipe)로 주고받는다. 모든 정수는 리틀 엔디언.
// 32비트 호스트와 64비트 평가 프로그램이 함께 쓰므로 헤더만으로 이루어져 있다.
//
// [연산자 오버로딩] 메시지를 스트림처럼 쓰고 읽는다. 클래스는 각자의 파일에 있다.
//   MessageWriter w;  w << ret << score << message;                                   MessageWriter.h
//   MessageReader r(data, n);  r >> ret >> score >> message;  if (!r) { 형식 오류 }   MessageReader.h
#pragma once
#include <cmath>
#include <cstdint>

#include "eval/ByteView.h"
#include "eval/MessageReader.h"
#include "eval/MessageWriter.h"

namespace fpe::proto {  // [중첩 네임스페이스]

constexpr uint32_t kRequestMagic = 0x51525046;   // "FPRQ"
constexpr uint32_t kResponseMagic = 0x53525046;  // "FPRS"
constexpr int kMaxTemplateBytes = 1000000;       // K-NBTC 규격: 템플릿은 이보다 작아야 한다
constexpr int kErrorMessageBytes = 256;
constexpr uint32_t kMaxMessageBytes = 64u * 1024 * 1024;

enum class Request : uint32_t { Hello = 1, Extract = 2, Compare = 3, Quit = 4 };

// 호스트 자체의 응답 상태 (알고리즘 함수의 반환값과는 별개)
enum class HostStatus : uint32_t {
    Ok = 0,          // 알고리즘 함수가 반환함 (반환값은 내용에 들어 있음)
    Exception = 1,   // 알고리즘 안에서 예외 발생 (메모리 접근 위반, 보호 영역 침범, C++ throw ...)
    LoadFailed = 2,  // DLL을 로드할 수 없거나 필수 함수가 없음
    BadRequest = 3,  // 잘못된 요청
};

// 성공을 반환했지만 규격과 맞지 않는 동작 (명세: "알고리즘 출력과 동작 불일치")
enum MismatchFlag : uint32_t {
    kWroteBeyondSize = 1u << 0,      // 알려 준 템플릿 크기 뒤쪽까지 썼음
    kSizeInvalid = 1u << 1,          // 성공인데 크기가 0 이하 또는 1,000,000 이상
    kReturnInvalid = 1u << 2,        // 반환값이 1(성공)도 0 이하(실패)도 아님
    kMessageUnterminated = 1u << 3,  // 오류 메시지가 256바이트 안에서 끝나지 않음
    kScoreOutOfRange = 1u << 4,      // 점수가 NaN이거나 [0, 1] 밖
    kScorePrecision = 1u << 5,       // 점수가 소수 셋째 자리보다 정밀함
    kInputModified = 1u << 6,        // 입력 버퍼(영상, 템플릿)를 고쳤음
};

// 점수가 소수 셋째 자리 값인지 검사한다 (규격: "최대 소수점 3째자리까지").
// float 변수로 계산한 점수(예: 수업 예제의 0.8f)는 double로 넘어오면서 0.800000011920929처럼
// 아주 작은 오차가 붙는다. float의 표현 오차는 3e-8 이하이므로, 1e-6 이하의 차이는 셋째 자리 값으로 본다.
// 0.8004처럼 넷째 자리 이하에 실제 값이 있으면 true.
constexpr double kScoreDecimalTolerance = 1e-6;
inline double roundScoreTo3(double score) { return std::round(score * 1000.0) / 1000.0; }
inline bool hasExtraDecimals(double score) { return std::fabs(score - roundScoreTo3(score)) > kScoreDecimalTolerance; }

// HostStatus::Exception 응답의 예외 종류
enum class Fault : uint32_t {
    Unknown = 0,
    AccessViolation = 1,
    GuardOverrunOutput = 2,  // 출력 버퍼 끝을 넘어 씀
    GuardOverrunInput = 3,   // 입력 버퍼 끝을 넘어 읽음
    StackOverflow = 4,
    CppException = 5,
    IllegalInstruction = 6,
    DivideByZero = 7
};

struct Header {
    uint32_t magic = 0;
    uint32_t type = 0;    // 요청이면 Request, 응답이면 HostStatus
    uint32_t length = 0;  // 뒤따르는 내용의 바이트 수
};

// 메시지 내용
//   Hello 요청: str dll경로(UTF-8)                    응답(Ok): u32 비트수 | str 설명
//   Extract 요청: u8 종류(0 등록, 1 인식) | i32 iType | u32 가로 | u32 세로 | bytes 영상
//   Extract 응답(Ok): i32 반환값 | i32 크기 | i32 오류코드 | str 메시지 | f64 ms | u32 flags | bytes 템플릿
//   Compare 요청: bytes 등록템플릿 | bytes 인식템플릿
//   Compare 응답(Ok): i32 반환값 | f64 점수 | i32 오류코드 | str 메시지 | f64 ms | u32 flags
//   Exception 응답: u32 Fault | u32 예외코드 | str 설명

}  // namespace fpe::proto

// 알고리즘 함수 호출 한 번의 기록 (로그 한 줄에 해당).
//
// [상속] 템플릿 추출(KISA_Enroll/Attempt)과 비교(KISA_Compare)는 공통 정보(상태, 반환값, 메시지, 시간 ...)가
// 같으므로 CallRecord에 한 번만 정의하고, 각자 필요한 정보만 파생 구조체에 더한다.
//
//   CallRecord ─┬ ExtractRecord  (+ 영상 번호, 등록/인식, 템플릿 크기)
//               └ CompareRecord  (+ 계획 번호, 점수, 지표 분류)
#pragma once
#include <cstdint>
#include <ostream>
#include <string>

#include "eval/Metrics.h"

namespace fpe {

// 호출 결과를 평가 프로그램이 판정한 상태
enum class CallStatus {
    Ok,         // 성공을 반환했고 모든 검사를 통과
    Fail,       // 실패를 반환 (반환값 0 이하)
    Mismatch,   // 성공이라고 했지만 출력/동작이 규격과 다름 (proto::MismatchFlag)
    Timeout,    // 제한 시간 안에 답이 없어 프로세스를 강제 종료
    Crash,      // 알고리즘이 예외를 일으켰거나 프로세스가 죽음
    ReadError,  // 영상을 읽을 수 없음 (K-NBTC처럼 추출 실패로 집계)
    Skipped,    // 필요한 템플릿이 없어 실행하지 않음
    Cancelled,  // 사용자가 중단
    HostError,  // 평가 프로그램 쪽 문제 (호스트 실행 불가, 통신 오류)
};

const char* toString(CallStatus status);  // "OK", "FAIL", ... (로그 파일에 쓰는 코드)
const char* toKorean(CallStatus status);  // "성공", "실패 반환", ... (화면과 리포트에 보여 주는 이름)
CallStatus callStatusFromString(const std::string& text);
std::ostream& operator<<(std::ostream& out, CallStatus status);  // [입출력 연산자 오버로딩] cout << status

const char* toCode(AttemptOutcome outcome);               // 로그용 짧은 코드 "OK", "EF", "AF", "MF"
AttemptOutcome attemptOutcomeFromCode(const std::string& code);

struct CallRecord {
    CallStatus status = CallStatus::Skipped;
    int ret = 0;        // 알고리즘 함수의 반환값
    int errorCode = 0;  // 알고리즘이 알려 준 오류 코드
    std::string message;  // 알고리즘이 알려 준 오류 메시지
    std::string detail;   // 평가 프로그램의 판단 근거 (예외 종류, 불일치 이유)
    double algoMs = 0;    // 함수 실행 시간 (호스트 안에서 측정)
    double wallMs = 0;    // 통신 포함 전체 시간
    uint32_t flags = 0;   // proto::MismatchFlag
    int worker = -1;      // 실행한 프로세스 번호
    bool done = false;    // 실행(또는 판정)이 끝났는지
    bool reused = false;  // 재수행 모드에서 이전 결과를 그대로 가져왔는지

    bool ok() const { return status == CallStatus::Ok; }
};

struct ExtractRecord : CallRecord {
    int sample = -1;     // 영상 번호
    bool enroll = true;  // true: KISA_Enroll, false: KISA_Attempt
    int size = 0;        // 템플릿 크기 (바이트)

    const char* functionName() const { return enroll ? "KISA_Enroll" : "KISA_Attempt"; }
};

struct CompareRecord : CallRecord {
    int planIndex = -1;  // Plan::comparisons 안의 번호 (실행 순서)
    AttemptOutcome outcome = AttemptOutcome::MatchFailure;
    double score = 0;     // 지표 계산에 쓰는 점수 (점수 정책 적용 후)
    double rawScore = 0;  // 알고리즘이 돌려준 그대로의 점수
};

}  // namespace fpe

// 평가 결과의 호출 상태를 함수별(KISA_Enroll, KISA_Attempt, KISA_Compare)로 센다.
//
// 리포트(오류 통계 표, FTE·FTA 원인, 첫 쪽 요약)와 GUI(실행 완료 요약, 결과 화면 타일)가 같은 셈을 쓴다.
// 계획에 있는 호출 중 판정이 끝난 것(done)만 센다.
#pragma once
#include <array>
#include <string>

#include "eval/CallRecord.h"
#include "eval/Plan.h"
#include "eval/RunResult.h"

namespace fpe {

class StatusCounts {
public:
    enum class Function { Enroll, Attempt, Compare };

    static StatusCounts from(const Plan& plan, const RunResult& run);

    size_t count(Function function, CallStatus status) const { return m_counts[index(function)][index(status)]; }
    size_t total(CallStatus status) const;  // 세 함수 합계
    size_t calls() const;                   // 판정이 끝난 호출 수
    size_t calls(Function function) const;
    // 평가 프로그램이 개입해야 했던 호출: 출력 불일치, 시간 초과, 충돌, 호스트 오류
    size_t problems() const;

    // 성공이 아닌 상태를 심각한 것부터 "시간 초과 2, 실패 반환 1" 처럼 (없으면 빈 글자)
    std::string describe(Function function) const;
    std::string describe() const;  // 세 함수 합계

    static constexpr size_t kStatusCount = static_cast<size_t>(CallStatus::HostError) + 1;
    static const std::array<CallStatus, 8>& severityOrder();  // 성공을 뺀 상태, 심각한 것부터

private:
    static size_t index(Function function) { return static_cast<size_t>(function); }
    static size_t index(CallStatus status) { return static_cast<size_t>(status); }
    template <typename CountOf>
    static std::string describeWith(CountOf countOf);

    std::array<std::array<size_t, kStatusCount>, 3> m_counts{};
};

}  // namespace fpe

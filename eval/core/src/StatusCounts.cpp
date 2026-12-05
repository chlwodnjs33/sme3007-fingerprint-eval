#include "eval/StatusCounts.h"

namespace fpe {

StatusCounts StatusCounts::from(const Plan& plan, const RunResult& run) {
    StatusCounts s;
    auto add = [&s](Function function, const CallRecord& record) {
        if (record.done) ++s.m_counts[index(function)][index(record.status)];
    };
    for (int i : plan.enrollSamples)
        if (static_cast<size_t>(i) < run.enrolls.size()) add(Function::Enroll, run.enrolls[i]);
    for (int i : plan.probeSamples)
        if (static_cast<size_t>(i) < run.attempts.size()) add(Function::Attempt, run.attempts[i]);
    for (const CompareRecord& record : run.compares) add(Function::Compare, record);
    return s;
}

size_t StatusCounts::total(CallStatus status) const {
    size_t n = 0;
    for (const auto& perFunction : m_counts) n += perFunction[index(status)];
    return n;
}

size_t StatusCounts::calls(Function function) const {
    size_t n = 0;
    for (size_t count : m_counts[index(function)]) n += count;
    return n;
}

size_t StatusCounts::calls() const { return calls(Function::Enroll) + calls(Function::Attempt) + calls(Function::Compare); }

size_t StatusCounts::problems() const {
    return total(CallStatus::Mismatch) + total(CallStatus::Timeout) + total(CallStatus::Crash) + total(CallStatus::HostError);
}

const std::array<CallStatus, 8>& StatusCounts::severityOrder() {
    // 평가 프로그램 개입 → 영상 문제 → 알고리즘이 실패를 알린 것 → 실행하지 않은 것
    static const std::array<CallStatus, 8> order{CallStatus::Crash,     CallStatus::Timeout, CallStatus::Mismatch, CallStatus::HostError,
                                                 CallStatus::ReadError, CallStatus::Fail,    CallStatus::Skipped,  CallStatus::Cancelled};
    return order;
}

// [함수 템플릿] 상태별 개수를 돌려주는 함수(람다)를 받아 같은 형식의 글자를 만든다
template <typename CountOf>
std::string StatusCounts::describeWith(CountOf countOf) {
    std::string out;
    for (CallStatus status : severityOrder()) {
        const size_t n = countOf(status);
        if (n == 0) continue;
        out += (out.empty() ? "" : ", ") + std::string(toKorean(status)) + " " + std::to_string(n);
    }
    return out;
}

std::string StatusCounts::describe(Function function) const {
    return describeWith([&](CallStatus status) { return count(function, status); });
}

std::string StatusCounts::describe() const {
    return describeWith([&](CallStatus status) { return total(status); });
}

}  // namespace fpe

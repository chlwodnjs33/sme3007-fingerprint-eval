#include "eval/CallRecord.h"

namespace fpe {

const char* toString(CallStatus status) {
    switch (status) {
        case CallStatus::Ok: return "OK";
        case CallStatus::Fail: return "FAIL";
        case CallStatus::Mismatch: return "MISMATCH";
        case CallStatus::Timeout: return "TIMEOUT";
        case CallStatus::Crash: return "CRASH";
        case CallStatus::ReadError: return "READ_ERROR";
        case CallStatus::Skipped: return "SKIPPED";
        case CallStatus::Cancelled: return "CANCELLED";
        case CallStatus::HostError: return "HOST_ERROR";
    }
    return "?";
}

const char* toKorean(CallStatus status) {
    switch (status) {
        case CallStatus::Ok: return "성공";
        case CallStatus::Fail: return "실패 반환";
        case CallStatus::Mismatch: return "출력 불일치";
        case CallStatus::Timeout: return "시간 초과";
        case CallStatus::Crash: return "충돌";
        case CallStatus::ReadError: return "영상 읽기 실패";
        case CallStatus::Skipped: return "미수행";
        case CallStatus::Cancelled: return "중단";
        case CallStatus::HostError: return "호스트 오류";
    }
    return "?";
}

CallStatus callStatusFromString(const std::string& text) {
    for (CallStatus s : {CallStatus::Ok, CallStatus::Fail, CallStatus::Mismatch, CallStatus::Timeout, CallStatus::Crash,
                         CallStatus::ReadError, CallStatus::Skipped, CallStatus::Cancelled, CallStatus::HostError})
        if (text == toString(s)) return s;
    return CallStatus::HostError;
}

std::ostream& operator<<(std::ostream& out, CallStatus status) { return out << toString(status); }

const char* toCode(AttemptOutcome outcome) {
    switch (outcome) {
        case AttemptOutcome::Ok: return "OK";
        case AttemptOutcome::EnrollFailure: return "EF";
        case AttemptOutcome::ProbeFailure: return "AF";
        case AttemptOutcome::MatchFailure: return "MF";
    }
    return "MF";
}

AttemptOutcome attemptOutcomeFromCode(const std::string& code) {
    if (code == "OK") return AttemptOutcome::Ok;
    if (code == "EF") return AttemptOutcome::EnrollFailure;
    if (code == "AF") return AttemptOutcome::ProbeFailure;
    return AttemptOutcome::MatchFailure;
}

}  // namespace fpe

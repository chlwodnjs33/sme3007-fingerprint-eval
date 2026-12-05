#include "eval/ReportDocument.h"

#include "eval/CallRecord.h"

namespace fpe {

ReportDocument::Tone ReportDocument::toneOf(const std::string& cell) {
    auto startsWith = [&cell](const std::string& prefix) { return cell.rfind(prefix, 0) == 0; };
    if (startsWith("통과")) return Tone::Good;
    if (startsWith("미달") || startsWith("결과 무효")) return Tone::Bad;
    // 평가 프로그램이 개입해야 했던 상태 (오류 표의 상태 칸)
    for (CallStatus status : {CallStatus::Crash, CallStatus::Timeout, CallStatus::Mismatch, CallStatus::HostError})
        if (startsWith(toKorean(status))) return Tone::Bad;
    return Tone::None;
}

}  // namespace fpe

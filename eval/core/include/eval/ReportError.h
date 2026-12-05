// 리포트를 만들 수 없을 때 던지는 예외.
#pragma once
#include <string>

#include "eval/EvalError.h"

namespace fpe {

class ReportError : public EvalError {
public:
    explicit ReportError(const std::string& message) : EvalError(message) {}
};

}  // namespace fpe

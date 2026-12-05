// 시험 계획(비교 쌍) 파일이나 시험 규칙이 잘못되었을 때 던지는 예외.
#pragma once
#include <string>

#include "eval/EvalError.h"

namespace fpe {

class PlanError : public EvalError {
public:
    explicit PlanError(const std::string& message) : EvalError(message) {}
};

}  // namespace fpe

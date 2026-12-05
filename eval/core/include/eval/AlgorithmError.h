// 알고리즘 DLL 또는 실행 호스트(AlgoHost)를 쓸 수 없을 때 던지는 예외.
#pragma once
#include <string>

#include "eval/EvalError.h"

namespace fpe {

class AlgorithmError : public EvalError {
public:
    explicit AlgorithmError(const std::string& message) : EvalError(message) {}
};

}  // namespace fpe

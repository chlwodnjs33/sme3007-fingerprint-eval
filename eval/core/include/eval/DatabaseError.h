// 테스트 DB 폴더 구성이 잘못되었을 때 던지는 예외.
#pragma once
#include <string>

#include "eval/EvalError.h"

namespace fpe {

class DatabaseError : public EvalError {
public:
    explicit DatabaseError(const std::string& message) : EvalError(message) {}
};

}  // namespace fpe

// 파일을 읽거나 쓸 수 없을 때 던지는 예외.
#pragma once
#include <string>

#include "eval/EvalError.h"

namespace fpe {

class FileError : public EvalError {
public:
    explicit FileError(const std::string& message) : EvalError(message) {}
};

}  // namespace fpe

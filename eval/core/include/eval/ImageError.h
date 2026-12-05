// 지문 영상을 해석할 수 없을 때 던지는 예외 (형식 오류, 지원하지 않는 형식).
#pragma once
#include <string>

#include "eval/EvalError.h"

namespace fpe {

class ImageError : public EvalError {
public:
    explicit ImageError(const std::string& message) : EvalError(message) {}
};

}  // namespace fpe

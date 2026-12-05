// 명령줄 사용법이 잘못되었을 때 던지는 예외 (main에서 사용법을 보여 주고 종료 코드 2).
// 평가 오류(fpe::EvalError)와 처리 방법이 다르므로 따로 둔다.
#pragma once
#include <stdexcept>
#include <string>

class UsageError : public std::runtime_error {
public:
    explicit UsageError(const std::string& message) : std::runtime_error(message) {}
};

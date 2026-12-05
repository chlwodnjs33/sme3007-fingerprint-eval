// 평가 프로그램의 모든 오류의 기반 클래스. 계층 전체는 Errors.h 에 설명이 있다.
#pragma once
#include <stdexcept>
#include <string>

namespace fpe {

class EvalError : public std::runtime_error {
public:
    explicit EvalError(const std::string& message) : std::runtime_error(message) {}
};

}  // namespace fpe

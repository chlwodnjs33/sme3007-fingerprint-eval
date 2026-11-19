// 평가 프로그램의 예외 클래스 계층.
//
// [예외 처리 + 상속] 모든 예외는 표준 예외 std::runtime_error를 상속한 EvalError에서 갈라져 나온다.
// 받는 쪽(GUI, 명령줄)은 catch 순서를 "구체적인 예외 → EvalError" 로 두어 종류별로 다르게 처리할 수 있다.
//
//   std::runtime_error
//     └ EvalError            평가 프로그램의 모든 오류
//         ├ FileError        파일을 읽거나 쓸 수 없음
//         ├ ImageError       지문 영상을 해석할 수 없음
//         ├ DatabaseError    테스트 DB 폴더 구성이 잘못됨
//         ├ PlanError        시험 계획(비교 쌍) 파일이 잘못됨
//         ├ AlgorithmError   DLL 또는 실행 호스트(AlgoHost)를 쓸 수 없음
//         └ ReportError      리포트를 만들 수 없음
//
// 주의: 알고리즘 함수 한 번의 실패(FAIL, TIMEOUT, CRASH ...)는 예외가 아니라 "결과"다.
// 평가는 그런 실패를 기록하고 계속 진행해야 하므로 CallRecord의 상태 값으로 남긴다.
#pragma once
#include <stdexcept>
#include <string>

namespace fpe {

class EvalError : public std::runtime_error {
public:
    explicit EvalError(const std::string& message) : std::runtime_error(message) {}
};

class FileError : public EvalError {
public:
    explicit FileError(const std::string& message) : EvalError(message) {}
};

class ImageError : public EvalError {
public:
    explicit ImageError(const std::string& message) : EvalError(message) {}
};

class DatabaseError : public EvalError {
public:
    explicit DatabaseError(const std::string& message) : EvalError(message) {}
};

class PlanError : public EvalError {
public:
    explicit PlanError(const std::string& message) : EvalError(message) {}
};

class AlgorithmError : public EvalError {
public:
    explicit AlgorithmError(const std::string& message) : EvalError(message) {}
};

class ReportError : public EvalError {
public:
    explicit ReportError(const std::string& message) : EvalError(message) {}
};

}  // namespace fpe

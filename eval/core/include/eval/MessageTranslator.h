// 평가 엔진의 메시지(로그, 오류 판단 근거, 예외)를 화면·리포트에 보여 줄 언어로 바꾸는 클래스.
//
// 로그 파일(events.log, extract.csv, compare.csv)에는 영어 원문을 그대로 남긴다. 그래야 같은 평가는 언제 해도
// 로그가 바이트 단위로 같고, 다른 도구로 읽기도 쉽다. 사람이 읽는 화면과 리포트에서만 번역해서 보여 준다.
//
// [추상 클래스 / 가상 함수]  MessageTranslator (추상: 무엇을 번역하는지만 정함)
//                               └ PatternTranslator        정규식 규칙 표로 번역
//                                    └ KoreanMessageTranslator  한국어 규칙 표
// 다른 언어가 필요하면 PatternTranslator를 상속한 클래스를 하나 더 만들면 된다 (쓰는 쪽 코드는 그대로).
#pragma once
#include <string>

namespace fpe {

class MessageTranslator {
public:
    virtual ~MessageTranslator() = default;  // [가상 소멸자] 기반 클래스 포인터로 지워도 파생 클래스 소멸자가 불린다
    virtual std::string translate(const std::string& message) const = 0;  // [순수 가상 함수]
};

}  // namespace fpe

// 평가 엔진의 영어 메시지 → 한국어 (화면과 리포트에 보여 줄 때만 사용, 로그 파일은 영어 원문 그대로).
//
// 규칙에 없는 메시지는 원문이 그대로 나온다 (정보가 사라지지 않는다).
//
// [상속] PatternTranslator의 규칙 표를 한국어 규칙으로 채운다.
// [static 멤버 함수] instance(): 규칙 표(정규식 70여 개)는 한 번만 만들어 프로그램 전체가 함께 쓴다.
#pragma once
#include "eval/PatternTranslator.h"

namespace fpe {

class KoreanMessageTranslator final : public PatternTranslator {
public:
    KoreanMessageTranslator();
    static const KoreanMessageTranslator& instance();
};

}  // namespace fpe

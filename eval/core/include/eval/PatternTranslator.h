// 정규식 규칙 표로 메시지를 번역한다.
//
// 규칙은 등록한 순서대로 메시지 전체에 적용된다 (긴 문장 규칙을 먼저, 단어 규칙을 나중에 등록한다).
// 같은 메시지가 여러 번 나오므로(예: 오류 목록의 "등록 템플릿 없음") 번역 결과를 기억해 두고 다시 쓴다.
//
// [상속] MessageTranslator의 translate()를 구현한다. 규칙 내용은 파생 클래스(KoreanMessageTranslator)가 채운다.
// [protected 멤버 함수] addRule()은 파생 클래스의 생성자에서만 부를 수 있다.
#pragma once
#include <mutex>
#include <regex>
#include <string>
#include <unordered_map>
#include <vector>

#include "eval/MessageTranslator.h"

namespace fpe {

class PatternTranslator : public MessageTranslator {
public:
    std::string translate(const std::string& message) const override;
    size_t ruleCount() const { return m_rules.size(); }

protected:
    // pattern: ECMAScript 정규식, replacement: $1, $2 ... 로 괄호 부분을 다시 넣을 수 있다
    void addRule(const std::string& pattern, const std::string& replacement);

private:
    struct Rule {
        std::regex pattern;
        std::string replacement;
    };
    std::vector<Rule> m_rules;
    mutable std::mutex m_cacheMutex;  // [mutable] const 함수(translate) 안에서도 캐시를 고칠 수 있게
    mutable std::unordered_map<std::string, std::string> m_cache;
};

}  // namespace fpe

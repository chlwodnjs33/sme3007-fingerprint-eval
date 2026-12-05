#include "eval/PatternTranslator.h"

namespace fpe {

void PatternTranslator::addRule(const std::string& pattern, const std::string& replacement) {
    m_rules.push_back({std::regex(pattern), replacement});
}

std::string PatternTranslator::translate(const std::string& message) const {
    if (message.empty()) return message;
    {
        std::lock_guard<std::mutex> lock(m_cacheMutex);
        const auto found = m_cache.find(message);
        if (found != m_cache.end()) return found->second;
    }
    std::string text = message;
    for (const Rule& rule : m_rules) text = std::regex_replace(text, rule.pattern, rule.replacement);
    std::lock_guard<std::mutex> lock(m_cacheMutex);
    if (m_cache.size() > 50000) m_cache.clear();  // 메모리가 끝없이 늘지 않게
    m_cache.emplace(message, text);
    return text;
}

}  // namespace fpe

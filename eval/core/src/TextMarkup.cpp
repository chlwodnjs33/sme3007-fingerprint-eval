#include "eval/TextMarkup.h"

#include "eval/Util.h"

namespace fpe {

std::vector<TextMarkup::Span> TextMarkup::parse(const std::string& text) {
    std::vector<Span> spans;
    std::string plain;
    size_t i = 0;
    while (i < text.size()) {
        const size_t open = text.find("_{", i);
        const size_t close = open == std::string::npos ? std::string::npos : text.find('}', open + 2);
        if (close == std::string::npos) {  // 더 이상 표기가 없다 (닫는 괄호가 없으면 글자 그대로)
            plain += text.substr(i);
            break;
        }
        plain += text.substr(i, open - i);
        if (!plain.empty()) spans.push_back({plain, false});
        plain.clear();
        spans.push_back({text.substr(open + 2, close - open - 2), true});
        i = close + 1;
    }
    if (!plain.empty()) spans.push_back({plain, false});
    return spans;
}

std::string TextMarkup::toHtml(const std::string& text) {
    std::string out;
    for (const Span& span : parse(text)) out += span.subscript ? "<sub>" + escapeXml(span.text) + "</sub>" : escapeXml(span.text);
    return out;
}

std::string TextMarkup::toPlain(const std::string& text) {
    std::string out;
    for (const Span& span : parse(text)) out += span.subscript ? "_" + span.text : span.text;
    return out;
}

}  // namespace fpe

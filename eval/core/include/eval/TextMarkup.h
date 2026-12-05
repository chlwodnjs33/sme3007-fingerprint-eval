// 리포트 글자 안의 아래첨자 표기 N_{G,MF} 를 형식별로 바꾼다.
//
// 수식은 아래첨자가 있어야 읽기 쉽다 (N_G,MF 보다 N 아래에 작게 G,MF). 리포트 문서 모델(ReportDocument)에는
// "_{...}" 표기로 적어 두고, HTML 작성기는 <sub>, Word 작성기는 아래첨자 글자 묶음(run), 화면(GUI)은 일반 글자로 바꾼다.
//
// [static 멤버 함수만 있는 클래스] 상태가 없는 변환 함수들을 한 클래스에 모았다.
#pragma once
#include <string>
#include <vector>

namespace fpe {

class TextMarkup {
public:
    // 글자 조각: 아래첨자인지 아닌지
    struct Span {
        std::string text;
        bool subscript = false;
    };

    TextMarkup() = delete;
    static std::vector<Span> parse(const std::string& text);  // "N_{EF} / N" → {"N"}, {"EF", 아래첨자}, {" / N"}
    static std::string toHtml(const std::string& text);       // XML 이스케이프 + <sub>…</sub>
    static std::string toPlain(const std::string& text);      // "N_{G,MF}" → "N_G,MF" (화면 표, CSV)
};

}  // namespace fpe

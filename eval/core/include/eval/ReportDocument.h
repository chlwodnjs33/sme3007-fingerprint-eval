// 리포트의 내용(문서 모델). 제목, 문단, 요약 카드, 표, 그래프가 순서대로 들어 있다.
// 같은 문서를 HtmlReportWriter와 DocxReportWriter가 각자의 형식으로 저장한다.
// 글자 안의 "_{...}"는 아래첨자 표기다 (TextMarkup).
#pragma once
#include <string>
#include <vector>

#include "eval/Chart.h"

namespace fpe {

using Table = std::vector<std::vector<std::string>>;  // 첫 행은 머리글

class ReportDocument {
public:
    struct Block {
        enum class Kind { Title, Heading1, Heading2, Paragraph, Note, Summary, Table, Chart } kind;
        std::string text;  // 제목·문단 글자, 그래프 설명
        Table rows;        // 표 (첫 행은 머리글). 요약 카드는 한 행이 카드 하나: {제목, 값, 설명, 색 이름}
        ChartKind chart = ChartKind::Det;
    };

    void addTitle(const std::string& text) { m_blocks.push_back({Block::Kind::Title, text, {}}); }
    void addHeading1(const std::string& text) { m_blocks.push_back({Block::Kind::Heading1, text, {}}); }
    void addHeading2(const std::string& text) { m_blocks.push_back({Block::Kind::Heading2, text, {}}); }
    void addParagraph(const std::string& text) { m_blocks.push_back({Block::Kind::Paragraph, text, {}}); }
    void addNote(const std::string& text) { m_blocks.push_back({Block::Kind::Note, text, {}}); }
    void addTable(Table rows) { m_blocks.push_back({Block::Kind::Table, "", std::move(rows)}); }
    // 첫 쪽의 핵심 지표 카드. 색 이름: "accent"(강조), "ok"(통과), "warning"(주의), "error"(미달·무효), ""(보통)
    void addSummary(Table cards) { m_blocks.push_back({Block::Kind::Summary, "", std::move(cards)}); }
    void addChart(ChartKind kind, const std::string& caption) { m_blocks.push_back({Block::Kind::Chart, caption, {}, kind}); }

    const std::vector<Block>& blocks() const { return m_blocks; }

    // 표 칸의 판정 색: 판정·상태 글자이면 좋음/나쁨, 아니면 없음 (두 작성기가 같은 기준을 쓴다)
    enum class Tone { None, Good, Bad };
    static Tone toneOf(const std::string& cell);
    std::string title() const { return m_blocks.empty() ? std::string() : m_blocks.front().text; }

private:
    std::vector<Block> m_blocks;
};

}  // namespace fpe

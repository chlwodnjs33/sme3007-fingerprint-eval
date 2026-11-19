// 리포트의 내용(문서 모델). 제목, 문단, 표, 그래프가 순서대로 들어 있다.
// 같은 문서를 HtmlReportWriter와 DocxReportWriter가 각자의 형식으로 저장한다.
#pragma once
#include <string>
#include <vector>

#include "eval/Chart.h"

namespace fpe {

using Table = std::vector<std::vector<std::string>>;  // 첫 행은 머리글

class ReportDocument {
public:
    struct Block {
        enum class Kind { Title, Heading1, Heading2, Paragraph, Note, Table, Chart } kind;
        std::string text;  // 제목·문단 글자, 그래프 설명
        Table rows;
        ChartKind chart = ChartKind::Det;
    };

    void addTitle(const std::string& text) { m_blocks.push_back({Block::Kind::Title, text, {}}); }
    void addHeading1(const std::string& text) { m_blocks.push_back({Block::Kind::Heading1, text, {}}); }
    void addHeading2(const std::string& text) { m_blocks.push_back({Block::Kind::Heading2, text, {}}); }
    void addParagraph(const std::string& text) { m_blocks.push_back({Block::Kind::Paragraph, text, {}}); }
    void addNote(const std::string& text) { m_blocks.push_back({Block::Kind::Note, text, {}}); }
    void addTable(Table rows) { m_blocks.push_back({Block::Kind::Table, "", std::move(rows)}); }
    void addChart(ChartKind kind, const std::string& caption) { m_blocks.push_back({Block::Kind::Chart, caption, {}, kind}); }

    const std::vector<Block>& blocks() const { return m_blocks; }
    std::string title() const { return m_blocks.empty() ? std::string() : m_blocks.front().text; }

private:
    std::vector<Block> m_blocks;
};

}  // namespace fpe

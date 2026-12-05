#include <sstream>

#include "eval/HtmlReportWriter.h"
#include "eval/TextMarkup.h"

namespace fpe {

namespace {
// 색은 화면(Theme.cpp)과 같은 값을 쓴다: 강조 #1f4fa8, 통과 #18794e, 주의 #b25e09, 미달 #c4320a
const char* kStyleSheet =
    ":root{--fg:#1d2330;--muted:#5d6675;--line:#d9dee7;--head:#eef2f8;--accent:#1f4fa8;--accent-soft:#e8eef9;"
    "--ok:#18794e;--warning:#b25e09;--error:#c4320a}\n"
    "body{font-family:'Malgun Gothic','Apple SD Gothic Neo',Segoe UI,sans-serif;color:var(--fg);max-width:1040px;margin:32px auto;"
    "padding:0 20px;line-height:1.55;background:#fff}\n"
    "h1.title{font-size:26px;margin:0 0 4px;color:var(--accent)}h1{font-size:20px;border-bottom:2px solid var(--accent);padding-bottom:4px;margin-top:36px}"
    "h2{font-size:16px;margin-top:22px}\n"
    "p.meta{color:var(--muted);margin:0 0 18px}p.note{color:var(--muted);font-size:13px}sub{font-size:72%;line-height:0}\n"
    // 첫 쪽 요약 카드: 한 줄에 나란히, 좁으면 줄바꿈
    ".cards{display:flex;flex-wrap:wrap;gap:10px;margin:6px 0 8px}"
    ".card{flex:1 1 150px;border:1px solid var(--line);border-radius:8px;padding:10px 14px;break-inside:avoid}"
    ".card .cap{color:var(--muted);font-size:13px}.card .val{font-size:22px;font-weight:700;line-height:1.3}"
    ".card .note{color:var(--muted);font-size:12px}"
    ".card.accent{border-color:var(--accent);background:var(--accent-soft)}.card.accent .val{color:var(--accent)}"
    ".card.ok .val{color:var(--ok)}.card.warning .val{color:var(--warning)}.card.error .val{color:var(--error)}\n"
    "table{border-collapse:collapse;width:100%;margin:10px 0;font-size:14px}th,td{border:1px solid var(--line);padding:6px 9px;"
    "text-align:left;vertical-align:top;word-break:break-word}th{background:var(--head)}tr:nth-child(even) td{background:#fafbfd}\n"
    // 첫 열(항목 이름) 너비를 고정해 값 열이 들쭉날쭉하지 않게
    "table.cols-2 td:first-child{width:22%}table.cols-3 td:first-child{width:24%}table.cols-3 td:nth-child(2){width:18%;white-space:nowrap}\n"
    "td.good{color:var(--ok);font-weight:bold}td.bad{color:var(--error);font-weight:bold}\n"
    "figure{margin:18px 0;text-align:center}figure svg{max-width:100%;height:auto;border:1px solid var(--line)}"
    "figcaption{color:var(--muted);font-size:13px;margin-top:6px}\n"
    // 인쇄(PDF로 저장): A4, 제목만 쪽 끝에 남지 않게, 표 행과 그림은 쪽 사이에서 잘리지 않게, 그림은 한 쪽에 두 개
    "@page{size:A4;margin:14mm}\n"
    "@media print{body{margin:0;max-width:none;padding:0;font-size:12px}h1{margin-top:20px}h1,h2{break-after:avoid}"
    "thead{display:table-header-group}tr,.card{break-inside:avoid}figure{break-inside:avoid;margin:8px 0}"
    "figure svg{max-height:112mm;width:auto}a{color:inherit;text-decoration:none}}\n";

std::string cellClass(const std::string& value) {
    switch (ReportDocument::toneOf(value)) {
        case ReportDocument::Tone::Good: return " class=\"good\"";
        case ReportDocument::Tone::Bad: return " class=\"bad\"";
        default: return "";
    }
}

void writeTable(std::ostringstream& o, const Table& rows) {
    o << "<table class=\"cols-" << rows.front().size() << "\">\n<thead><tr>";
    for (const std::string& h : rows.front()) o << "<th>" << TextMarkup::toHtml(h) << "</th>";
    o << "</tr></thead>\n<tbody>\n";
    for (size_t r = 1; r < rows.size(); ++r) {
        o << "<tr>";
        for (const std::string& cell : rows[r]) o << "<td" << cellClass(cell) << ">" << TextMarkup::toHtml(cell) << "</td>";
        o << "</tr>\n";
    }
    o << "</tbody></table>\n";
}

// 요약 카드: 한 행 = {제목, 값, 설명, 색 이름}
void writeSummary(std::ostringstream& o, const Table& cards) {
    o << "<div class=\"cards\">\n";
    for (const std::vector<std::string>& c : cards) {
        const std::string tone = c.size() > 3 && !c[3].empty() ? " " + c[3] : "";
        o << "<div class=\"card" << tone << "\"><div class=\"cap\">" << TextMarkup::toHtml(c[0]) << "</div><div class=\"val\">"
          << TextMarkup::toHtml(c[1]) << "</div><div class=\"note\">" << TextMarkup::toHtml(c.size() > 2 ? c[2] : "") << "</div></div>\n";
    }
    o << "</div>\n";
}
}  // namespace

void HtmlReportWriter::write(const ReportDocument& doc, const fs::path& file) const {
    std::ostringstream o;
    o << "<!DOCTYPE html>\n<html lang=\"ko\"><head><meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width, "
         "initial-scale=1\">\n<title>"
      << escapeXml(doc.title()) << "</title>\n<style>\n" << kStyleSheet << "</style></head><body>\n";
    using Kind = ReportDocument::Block::Kind;
    for (const ReportDocument::Block& b : doc.blocks()) {
        switch (b.kind) {
            case Kind::Title: o << "<h1 class=\"title\">" << escapeXml(b.text) << "</h1>\n"; break;
            case Kind::Heading1: o << "<h1>" << escapeXml(b.text) << "</h1>\n"; break;
            case Kind::Heading2: o << "<h2>" << escapeXml(b.text) << "</h2>\n"; break;
            case Kind::Paragraph: o << "<p class=\"meta\">" << TextMarkup::toHtml(b.text) << "</p>\n"; break;
            case Kind::Note: o << "<p class=\"note\">" << TextMarkup::toHtml(b.text) << "</p>\n"; break;
            case Kind::Summary: writeSummary(o, b.rows); break;
            case Kind::Table: writeTable(o, b.rows); break;
            case Kind::Chart: {
                const std::unique_ptr<Chart> chart = Chart::create(b.chart, m_metrics, m_style);
                std::string svg = chart->toSvg();
                svg.erase(0, svg.find("<svg"));  // XML 선언은 HTML 안에서 빼고 넣는다
                o << "<figure>" << svg << "<figcaption>" << escapeXml(b.text) << " &middot; <a href=\"figures/" << chart->fileStem()
                  << ".svg\">SVG</a> <a href=\"figures/" << chart->fileStem() << ".pdf\">PDF</a></figcaption></figure>\n";
                break;
            }
        }
    }
    o << "</body></html>\n";
    writeTextFile(file, o.str());
}

}  // namespace fpe

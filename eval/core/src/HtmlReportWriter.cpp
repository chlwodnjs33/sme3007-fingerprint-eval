#include <sstream>

#include "eval/ReportWriter.h"

namespace fpe {

namespace {
const char* kStyleSheet =
    ":root{--fg:#1d2330;--muted:#5d6675;--line:#d9dee7;--head:#eef2f8;--accent:#1f4fa8;--pass:#18794e;--fail:#c4320a}\n"
    "body{font-family:'Malgun Gothic','Apple SD Gothic Neo',Segoe UI,sans-serif;color:var(--fg);max-width:1040px;margin:32px auto;"
    "padding:0 20px;line-height:1.55;background:#fff}\n"
    "h1.title{font-size:26px;margin:0 0 4px;color:var(--accent)}h1{font-size:20px;border-bottom:2px solid var(--accent);padding-bottom:4px;margin-top:36px}"
    "h2{font-size:16px;margin-top:22px}\n"
    "p.meta{color:var(--muted);margin:0 0 18px}p.note{color:var(--muted);font-size:13px}\n"
    "table{border-collapse:collapse;width:100%;margin:10px 0;font-size:14px}th,td{border:1px solid var(--line);padding:6px 9px;"
    "text-align:left;vertical-align:top;word-break:break-word}th{background:var(--head)}tr:nth-child(even) td{background:#fafbfd}\n"
    "td.pass{color:var(--pass);font-weight:bold}td.fail{color:var(--fail);font-weight:bold}\n"
    "figure{margin:18px 0;text-align:center}figure svg{max-width:100%;height:auto;border:1px solid var(--line)}"
    "figcaption{color:var(--muted);font-size:13px;margin-top:6px}\n"
    "@media print{body{margin:0}h1{break-after:avoid}figure{break-inside:avoid}}\n";

// 판정 값에 색을 입히기 위한 class 속성
std::string cellClass(const std::string& value) {
    if (value.rfind("PASS", 0) == 0) return " class=\"pass\"";
    if (value.rfind("FAIL", 0) == 0 || value == "CRASH" || value == "TIMEOUT" || value == "MISMATCH") return " class=\"fail\"";
    return "";
}

void writeTable(std::ostringstream& o, const Table& rows) {
    o << "<table>\n<tr>";
    for (const std::string& h : rows.front()) o << "<th>" << escapeXml(h) << "</th>";
    o << "</tr>\n";
    for (size_t r = 1; r < rows.size(); ++r) {
        o << "<tr>";
        for (const std::string& cell : rows[r]) o << "<td" << cellClass(cell) << ">" << escapeXml(cell) << "</td>";
        o << "</tr>\n";
    }
    o << "</table>\n";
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
            case Kind::Paragraph: o << "<p class=\"meta\">" << escapeXml(b.text) << "</p>\n"; break;
            case Kind::Note: o << "<p class=\"note\">" << escapeXml(b.text) << "</p>\n"; break;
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

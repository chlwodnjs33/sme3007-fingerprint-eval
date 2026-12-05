// Word 문서(.docx) 작성. docx 파일은 XML 파일 몇 개를 ZIP으로 묶은 것이다 (Office Open XML).
//   [Content_Types].xml, _rels/.rels, docProps/core.xml, word/document.xml, word/styles.xml,
//   word/_rels/document.xml.rels, word/media/*.emf (그래프)
#include <algorithm>

#include "eval/Errors.h"
#include "eval/DocxReportWriter.h"
#include "eval/TextMarkup.h"
#include "eval/ZipWriter.h"

namespace fpe {

namespace {
// 그래프 EMF 파일을 잠시 만들어 둘 임시 폴더.
// [RAII] 생성자에서 만들고 소멸자에서 지운다. 중간에 예외가 나도 소멸자가 불리므로 폴더가 남지 않는다.
class TemporaryFolder {
public:
    explicit TemporaryFolder(fs::path path) : m_path(std::move(path)) {
        std::error_code ec;
        fs::create_directories(m_path, ec);
    }
    ~TemporaryFolder() {
        std::error_code ec;
        fs::remove_all(m_path, ec);
    }
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;
    const fs::path& path() const { return m_path; }

private:
    fs::path m_path;
};

// ---- WordprocessingML 조각 만들기
// 글자 묶음(run) 여러 개: "_{...}" 아래첨자 표기는 아래첨자 run으로 나눈다 (TextMarkup)
std::string textRun(const std::string& text, bool bold = false, const char* color = nullptr, int halfPoints = 0) {
    std::string props;
    if (bold) props += "<w:b/>";
    if (color) props += std::string("<w:color w:val=\"") + color + "\"/>";
    if (halfPoints > 0) props += "<w:sz w:val=\"" + std::to_string(halfPoints) + "\"/><w:szCs w:val=\"" + std::to_string(halfPoints) + "\"/>";
    std::string runs;
    for (const TextMarkup::Span& span : TextMarkup::parse(text)) {
        const std::string spanProps = props + (span.subscript ? "<w:vertAlign w:val=\"subscript\"/>" : "");
        runs += "<w:r>" + (spanProps.empty() ? "" : "<w:rPr>" + spanProps + "</w:rPr>") + "<w:t xml:space=\"preserve\">" +
                escapeXml(span.text) + "</w:t></w:r>";
    }
    return runs;
}

std::string paragraph(const std::string& style, const std::string& runs) {
    const std::string props = style.empty() ? "" : "<w:pPr><w:pStyle w:val=\"" + style + "\"/></w:pPr>";
    return "<w:p>" + props + runs + "</w:p>";
}

// 열 너비 (Word의 pct 단위: 5000 = 100 %)
std::vector<int> columnWidths(size_t columns) {
    switch (columns) {
        case 2: return {1250, 3750};
        case 3: return {1300, 1400, 2300};
        case 4: return {1400, 1200, 1200, 1200};
        default: return std::vector<int>(columns, static_cast<int>(5000 / std::max<size_t>(1, columns)));
    }
}

// 색은 화면(Theme.cpp), HTML 리포트와 같은 값
const char* verdictColor(const std::string& value) {
    switch (ReportDocument::toneOf(value)) {
        case ReportDocument::Tone::Good: return "18794E";
        case ReportDocument::Tone::Bad: return "C4320A";
        default: return nullptr;
    }
}

// 요약 카드: 한 행짜리 표, 칸마다 {제목(작게), 값(크게), 설명(작게)}. 강조 카드는 옅은 파란 바탕.
std::string summaryCards(const Table& cards) {
    if (cards.empty()) return "";
    const int width = static_cast<int>(5000 / cards.size());
    std::string t =
        "<w:tbl><w:tblPr><w:tblW w:w=\"5000\" w:type=\"pct\"/>"
        "<w:tblBorders><w:top w:val=\"single\" w:sz=\"4\" w:color=\"D9DEE7\"/><w:left w:val=\"single\" w:sz=\"4\" w:color=\"D9DEE7\"/>"
        "<w:bottom w:val=\"single\" w:sz=\"4\" w:color=\"D9DEE7\"/><w:right w:val=\"single\" w:sz=\"4\" w:color=\"D9DEE7\"/>"
        "<w:insideV w:val=\"single\" w:sz=\"4\" w:color=\"D9DEE7\"/></w:tblBorders>"
        "<w:tblCellMar><w:top w:w=\"80\" w:type=\"dxa\"/><w:left w:w=\"120\" w:type=\"dxa\"/><w:bottom w:w=\"80\" w:type=\"dxa\"/>"
        "<w:right w:w=\"120\" w:type=\"dxa\"/></w:tblCellMar></w:tblPr><w:tr><w:trPr><w:cantSplit/></w:trPr>";
    for (const std::vector<std::string>& c : cards) {
        const std::string tone = c.size() > 3 ? c[3] : "";
        const char* valueColor = tone == "accent" ? "1F4FA8" : tone == "ok" ? "18794E" : tone == "warning" ? "B25E09" : tone == "error" ? "C4320A" : nullptr;
        const std::string shade = tone == "accent" ? "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"E8EEF9\"/>" : "";
        t += "<w:tc><w:tcPr><w:tcW w:w=\"" + std::to_string(width) + "\" w:type=\"pct\"/>" + shade + "</w:tcPr>" +
             paragraph("TableText", textRun(c[0], false, "5D6675", 16)) + paragraph("TableText", textRun(c[1], true, valueColor, 30)) +
             paragraph("TableText", textRun(c.size() > 2 ? c[2] : "", false, "5D6675", 15)) + "</w:tc>";
    }
    return t + "</w:tr></w:tbl>" + paragraph("", "");
}

std::string table(const Table& rows) {
    const std::vector<int> widths = columnWidths(rows.empty() ? 0 : rows.front().size());
    std::string t =
        "<w:tbl><w:tblPr><w:tblStyle w:val=\"ReportTable\"/><w:tblW w:w=\"5000\" w:type=\"pct\"/>"
        "<w:tblBorders><w:top w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/><w:left w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/>"
        "<w:bottom w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/><w:right w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/>"
        "<w:insideH w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/><w:insideV w:val=\"single\" w:sz=\"4\" w:color=\"BFC6D2\"/></w:tblBorders>"
        "<w:tblCellMar><w:left w:w=\"90\" w:type=\"dxa\"/><w:right w:w=\"90\" w:type=\"dxa\"/></w:tblCellMar></w:tblPr>";
    for (size_t r = 0; r < rows.size(); ++r) {
        t += r == 0 ? "<w:tr><w:trPr><w:tblHeader/></w:trPr>" : "<w:tr>";  // 첫 행은 쪽마다 반복되는 머리글
        for (size_t col = 0; col < rows[r].size(); ++col) {
            const std::string& cell = rows[r][col];
            const char* color = r > 0 ? verdictColor(cell) : nullptr;
            const std::string width = col < widths.size() ? "<w:tcW w:w=\"" + std::to_string(widths[col]) + "\" w:type=\"pct\"/>" : "";
            const std::string shade = r == 0 ? "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"E8EDF5\"/>" : "";
            t += "<w:tc><w:tcPr>" + width + shade + "</w:tcPr>" + paragraph("TableText", textRun(cell, r == 0 || color != nullptr, color)) + "</w:tc>";
        }
        t += "</w:tr>";
    }
    return t + "</w:tbl>" + paragraph("", "");
}

std::string image(const std::string& relationId, int id, const std::string& name, long cx, long cy) {
    const std::string sid = std::to_string(id), w = std::to_string(cx), h = std::to_string(cy);
    return "<w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr><w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\">"
           "<wp:extent cx=\"" + w + "\" cy=\"" + h + "\"/><wp:docPr id=\"" + sid + "\" name=\"" + name +
           "\"/><a:graphic xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">"
           "<a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
           "<pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:nvPicPr><pic:cNvPr id=\"" + sid +
           "\" name=\"" + name + "\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"" + relationId +
           "\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + w +
           "\" cy=\"" + h + "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic>"
           "</wp:inline></w:drawing></w:r></w:p>";
}

const char* kXmlHeader = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";

const char* kStyles =
    "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
    "<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Malgun Gothic\" w:hAnsi=\"Malgun Gothic\" w:eastAsia=\"Malgun Gothic\" w:cs=\"Malgun Gothic\"/>"
    "<w:sz w:val=\"20\"/><w:szCs w:val=\"20\"/><w:lang w:val=\"en-US\" w:eastAsia=\"ko-KR\"/></w:rPr></w:rPrDefault>"
    "<w:pPrDefault><w:pPr><w:spacing w:after=\"80\" w:line=\"276\" w:lineRule=\"auto\"/></w:pPr></w:pPrDefault></w:docDefaults>"
    "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Title\"><w:name w:val=\"Title\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:spacing w:after=\"60\"/></w:pPr>"
    "<w:rPr><w:b/><w:color w:val=\"1F4FA8\"/><w:sz w:val=\"40\"/><w:szCs w:val=\"40\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/>"
    "<w:pPr><w:keepNext/><w:spacing w:before=\"360\" w:after=\"120\"/><w:pBdr><w:bottom w:val=\"single\" w:sz=\"8\" w:color=\"1F4FA8\"/></w:pBdr>"
    "<w:outlineLvl w:val=\"0\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"30\"/><w:szCs w:val=\"30\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading2\"><w:name w:val=\"heading 2\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/>"
    "<w:pPr><w:keepNext/><w:spacing w:before=\"240\" w:after=\"80\"/><w:outlineLvl w:val=\"1\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"24\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Note\"><w:name w:val=\"Note\"/><w:basedOn w:val=\"Normal\"/><w:rPr><w:color w:val=\"5D6675\"/>"
    "<w:sz w:val=\"17\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Caption\"><w:name w:val=\"caption\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:jc w:val=\"center\"/></w:pPr>"
    "<w:rPr><w:color w:val=\"5D6675\"/><w:sz w:val=\"18\"/></w:rPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"TableText\"><w:name w:val=\"Table Text\"/><w:basedOn w:val=\"Normal\"/>"
    "<w:pPr><w:spacing w:before=\"20\" w:after=\"20\"/></w:pPr><w:rPr><w:sz w:val=\"18\"/></w:rPr></w:style>"
    "<w:style w:type=\"table\" w:styleId=\"ReportTable\"><w:name w:val=\"Report Table\"/></w:style>"
    "</w:styles>";

const char* kContentTypes =
    "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
    "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
    "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
    "<Default Extension=\"emf\" ContentType=\"image/x-emf\"/>"
    "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
    "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
    "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
    "</Types>";

const char* kRootRelations =
    "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
    "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
    "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
    "</Relationships>";
}  // namespace

void DocxReportWriter::write(const ReportDocument& doc, const fs::path& file) const {
    const TemporaryFolder temp(file.parent_path() / ".docx_tmp");
    std::string body;
    std::vector<std::pair<std::string, std::vector<uint8_t>>> media;  // 그림 파일 이름 → EMF 내용
    std::string relations =
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rIdStyles\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>";
    int imageCount = 0;

    using Kind = ReportDocument::Block::Kind;
    for (const ReportDocument::Block& b : doc.blocks()) {
        switch (b.kind) {
            case Kind::Title: body += paragraph("Title", textRun(b.text)); break;
            case Kind::Heading1: body += paragraph("Heading1", textRun(b.text)); break;
            case Kind::Heading2: body += paragraph("Heading2", textRun(b.text)); break;
            case Kind::Paragraph: body += paragraph("", textRun(b.text, false, "5D6675")); break;
            case Kind::Note: body += paragraph("Note", textRun(b.text)); break;
            case Kind::Summary: body += summaryCards(b.rows); break;
            case Kind::Table: body += table(b.rows); break;
            case Kind::Chart: {
                ++imageCount;
                const std::unique_ptr<Chart> chart = Chart::create(b.chart, m_metrics, m_style);
                const std::string name = std::string(chart->fileStem()) + ".emf";
                try {
                    chart->saveEmf(temp.path() / name);
                    media.push_back({name, readFile(temp.path() / name)});
                } catch (const EvalError&) {
                    throw ReportError("cannot render chart " + name);
                }
                const std::string relationId = "rIdImg" + std::to_string(imageCount);
                relations += "<Relationship Id=\"" + relationId +
                             "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/" + name + "\"/>";
                const long cx = 5040000, cy = cx * 3 / 4;  // 너비 14 cm, 4:3 (A4 한 쪽에 그림 2개)
                body += image(relationId, imageCount, name, cx, cy);
                body += paragraph("Caption", textRun(b.text));
                break;
            }
        }
    }
    relations += "</Relationships>";
    const std::string document =
        std::string(kXmlHeader) +
        "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
        "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
        "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
        "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><w:body>" +
        body +
        "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:pgMar w:top=\"1134\" w:right=\"1134\" w:bottom=\"1134\" w:left=\"1134\" "
        "w:header=\"709\" w:footer=\"709\" w:gutter=\"0\"/></w:sectPr></w:body></w:document>";
    const std::string core = std::string(kXmlHeader) +
                             "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
                             "xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:title>" +
                             escapeXml(doc.title()) + "</dc:title><dc:creator>fpeval</dc:creator></cp:coreProperties>";

    ZipWriter zip;
    zip.add("[Content_Types].xml", std::string(kXmlHeader) + kContentTypes);
    zip.add("_rels/.rels", std::string(kXmlHeader) + kRootRelations);
    zip.add("docProps/core.xml", core);
    zip.add("word/document.xml", document);
    zip.add("word/styles.xml", std::string(kXmlHeader) + kStyles);
    zip.add("word/_rels/document.xml.rels", std::string(kXmlHeader) + relations);
    for (const auto& [name, bytes] : media) zip.add("word/media/" + name, bytes.data(), bytes.size());
    const std::vector<uint8_t> archive = zip.finish();
    try {
        writeFile(file, archive.data(), archive.size());
    } catch (const FileError&) {
        throw ReportError("cannot write " + toUtf8(file) + " (is it open in Word?)");
    }
}

}  // namespace fpe

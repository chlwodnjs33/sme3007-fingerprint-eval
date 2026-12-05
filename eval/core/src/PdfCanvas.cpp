#include "eval/PdfCanvas.h"

#include <cstdio>

#include "eval/SvgCanvas.h"  // svgNumber: 같은 숫자 표기를 쓴다

namespace fpe {

namespace {
inline std::string num(double v) { return svgNumber(v); }

// Helvetica 글자 폭 (1/1000 em, ASCII 32~126). 가운데/오른쪽 정렬 위치를 계산할 때 쓴다.
const short kHelveticaWidths[95] = {
    278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556, 556, 556, 556, 556,
    556, 556, 278, 278, 584, 584, 584, 556, 1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778,
    667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556, 333, 556, 556, 500, 556, 556, 278, 556,
    556, 222, 222, 500, 222, 833, 556, 556, 556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584};

double textWidth(const std::string& text, double size, bool bold) {
    double w = 0;
    for (unsigned char c : text) w += (c >= 32 && c < 127) ? kHelveticaWidths[c - 32] : 556;
    return w * size / 1000.0 * (bold ? 1.06 : 1.0);
}

std::string color(Rgb c, bool stroke) {
    return num(c.r / 255.0) + " " + num(c.g / 255.0) + " " + num(c.b / 255.0) + (stroke ? " RG\n" : " rg\n");
}
}  // namespace

PdfCanvas::PdfCanvas(double width, double height) : m_width(width), m_height(height) {}

void PdfCanvas::line(double x1, double y1, double x2, double y2, Rgb c, double w, bool dashed) {
    m_operators += color(c, true) + num(w) + " w\n" + (dashed ? "[4 3] 0 d\n" : "[] 0 d\n") + num(x1) + " " + num(flipY(y1)) +
                   " m " + num(x2) + " " + num(flipY(y2)) + " l S\n";
}

void PdfCanvas::polyline(const std::vector<Point>& points, Rgb c, double w, bool dashed) {
    if (points.size() < 2) return;
    m_operators += color(c, true) + num(w) + " w\n" + (dashed ? "[7 4] 0 d\n" : "[] 0 d\n") + "1 j\n";
    for (size_t i = 0; i < points.size(); ++i) m_operators += num(points[i].x) + " " + num(flipY(points[i].y)) + (i ? " l\n" : " m\n");
    m_operators += "S\n";
}

void PdfCanvas::fillRect(double x, double y, double w, double h, Rgb fill) {
    if (w <= 0 || h <= 0) return;
    m_operators += color(fill, false) + num(x) + " " + num(m_height - y - h) + " " + num(w) + " " + num(h) + " re f\n";
}

void PdfCanvas::strokeRect(double x, double y, double w, double h, Rgb c, double lineWidth) {
    m_operators += color(c, true) + num(lineWidth) + " w\n[] 0 d\n" + num(x) + " " + num(m_height - y - h) + " " + num(w) + " " +
                   num(h) + " re S\n";
}

void PdfCanvas::fillCircle(double cx, double cy, double r, Rgb fill, Rgb stroke) {
    // 원을 베지어 곡선 4개로 근사한다
    const double k = 0.5523 * r, y = flipY(cy);
    m_operators += color(fill, false) + color(stroke, true) + "0.8 w\n[] 0 d\n";
    m_operators += num(cx + r) + " " + num(y) + " m\n";
    m_operators += num(cx + r) + " " + num(y + k) + " " + num(cx + k) + " " + num(y + r) + " " + num(cx) + " " + num(y + r) + " c\n";
    m_operators += num(cx - k) + " " + num(y + r) + " " + num(cx - r) + " " + num(y + k) + " " + num(cx - r) + " " + num(y) + " c\n";
    m_operators += num(cx - r) + " " + num(y - k) + " " + num(cx - k) + " " + num(y - r) + " " + num(cx) + " " + num(y - r) + " c\n";
    m_operators += num(cx + k) + " " + num(y - r) + " " + num(cx + r) + " " + num(y - k) + " " + num(cx + r) + " " + num(y) + " c\nB\n";
}

void PdfCanvas::text(double x, double y, const std::string& t, double size, Rgb c, HAlign align, bool bold, bool rotated) {
    std::string escaped;  // PDF 문자열에서 ( ) \ 는 이스케이프, ASCII 밖은 ?
    for (unsigned char ch : t) {
        if (ch == '(' || ch == ')' || ch == '\\') escaped += '\\', escaped += static_cast<char>(ch);
        else escaped += (ch >= 32 && ch < 127) ? static_cast<char>(ch) : '?';
    }
    const double w = textWidth(t, size, bold);
    const double offset = align == HAlign::Left ? 0 : align == HAlign::Center ? w / 2 : w;
    m_operators += color(c, false) + "BT\n/" + (bold ? "F2 " : "F1 ") + num(size) + " Tf\n";
    if (rotated) m_operators += "0 1 -1 0 " + num(x) + " " + num(m_height - y - offset) + " Tm\n";  // 아래에서 위로
    else m_operators += "1 0 0 1 " + num(x - offset) + " " + num(flipY(y)) + " Tm\n";
    m_operators += "(" + escaped + ") Tj\nET\n";
}

std::vector<uint8_t> PdfCanvas::document() const {
    std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<size_t> offsets;  // 객체마다 파일 안 위치 (상호 참조 표에 필요)
    auto object = [&](const std::string& body) {
        offsets.push_back(out.size());
        out += std::to_string(offsets.size()) + " 0 obj\n" + body + "\nendobj\n";
    };
    object("<< /Type /Catalog /Pages 2 0 R >>");
    object("<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
    object("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + num(m_width) + " " + num(m_height) +
           "] /Contents 4 0 R /Resources << /Font << /F1 5 0 R /F2 6 0 R >> >> >>");
    const std::string content = "1 1 1 rg 0 0 " + num(m_width) + " " + num(m_height) + " re f\n" + m_operators;
    object("<< /Length " + std::to_string(content.size()) + " >>\nstream\n" + content + "\nendstream");
    object("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>");
    object("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>");
    const size_t xref = out.size();
    out += "xref\n0 " + std::to_string(offsets.size() + 1) + "\n0000000000 65535 f \n";
    for (size_t o : offsets) {
        char entry[24];
        std::snprintf(entry, sizeof entry, "%010zu 00000 n \n", o);
        out += entry;
    }
    out += "trailer\n<< /Size " + std::to_string(offsets.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
    return std::vector<uint8_t>(out.begin(), out.end());
}

}  // namespace fpe

#include "eval/SvgCanvas.h"

#include <cstdio>

#include "eval/Util.h"

namespace fpe {

std::string svgNumber(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.2f", value);
    std::string s = buffer;
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}

namespace {
std::string hexColor(Rgb c) {
    char buffer[8];
    std::snprintf(buffer, sizeof buffer, "#%02x%02x%02x", c.r, c.g, c.b);
    return buffer;
}
inline std::string num(double v) { return svgNumber(v); }  // 아래 코드를 짧게 쓰기 위한 이름
}  // namespace

SvgCanvas::SvgCanvas(double width, double height) : m_width(width), m_height(height) {}

void SvgCanvas::line(double x1, double y1, double x2, double y2, Rgb c, double w, bool dashed) {
    m_body += "<line x1=\"" + num(x1) + "\" y1=\"" + num(y1) + "\" x2=\"" + num(x2) + "\" y2=\"" + num(y2) + "\" stroke=\"" +
              hexColor(c) + "\" stroke-width=\"" + num(w) + "\"" + (dashed ? " stroke-dasharray=\"4 3\"" : "") + "/>\n";
}

void SvgCanvas::polyline(const std::vector<Point>& points, Rgb c, double w, bool dashed) {
    if (points.size() < 2) return;
    m_body += "<polyline fill=\"none\" stroke=\"" + hexColor(c) + "\" stroke-width=\"" + num(w) + "\" stroke-linejoin=\"round\"" + (dashed ? std::string(" stroke-dasharray=\"7 4\"") : std::string()) + " points=\"";
    for (const Point& p : points) m_body += num(p.x) + "," + num(p.y) + " ";
    m_body += "\"/>\n";
}

void SvgCanvas::fillRect(double x, double y, double w, double h, Rgb fill) {
    if (w <= 0 || h <= 0) return;
    m_body += "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w) + "\" height=\"" + num(h) + "\" fill=\"" +
              hexColor(fill) + "\"/>\n";
}

void SvgCanvas::strokeRect(double x, double y, double w, double h, Rgb c, double lineWidth) {
    m_body += "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w) + "\" height=\"" + num(h) +
              "\" fill=\"none\" stroke=\"" + hexColor(c) + "\" stroke-width=\"" + num(lineWidth) + "\"/>\n";
}

void SvgCanvas::fillCircle(double cx, double cy, double r, Rgb fill, Rgb stroke) {
    m_body += "<circle cx=\"" + num(cx) + "\" cy=\"" + num(cy) + "\" r=\"" + num(r) + "\" fill=\"" + hexColor(fill) + "\" stroke=\"" +
              hexColor(stroke) + "\"/>\n";
}

void SvgCanvas::text(double x, double y, const std::string& t, double size, Rgb c, HAlign align, bool bold, bool rotated) {
    const char* anchor = align == HAlign::Left ? "start" : align == HAlign::Center ? "middle" : "end";
    m_body += "<text x=\"" + num(x) + "\" y=\"" + num(y) + "\" font-size=\"" + num(size) + "\" fill=\"" + hexColor(c) +
              "\" text-anchor=\"" + anchor + "\"" + (bold ? " font-weight=\"bold\"" : "") +
              (rotated ? " transform=\"rotate(-90 " + num(x) + " " + num(y) + ")\"" : "") + ">" + escapeXml(t) + "</text>\n";
}

std::string SvgCanvas::document() const {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + num(m_width) +
           "\" height=\"" + num(m_height) + "\" viewBox=\"0 0 " + num(m_width) + " " + num(m_height) +
           "\" font-family=\"Arial, Helvetica, 'Malgun Gothic', sans-serif\">\n<rect x=\"0\" y=\"0\" width=\"" + num(m_width) +
           "\" height=\"" + num(m_height) + "\" fill=\"#ffffff\"/>\n" + m_body + "</svg>\n";
}

}  // namespace fpe

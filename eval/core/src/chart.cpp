#include "eval/chart.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fpe {

namespace {
std::string num(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", v);
    std::string s = b;
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}
std::string hex(Rgb c) {
    char b[8];
    std::snprintf(b, sizeof b, "#%02x%02x%02x", c.r, c.g, c.b);
    return b;
}
std::string xmlEscape(const std::string& s) {
    std::string o;
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            default: o += c;
        }
    }
    return o;
}

// Helvetica advance widths (1/1000 em) for ASCII 32..126 — used to align PDF text.
const short kHelvetica[95] = {278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556,
                              556, 556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556, 1015, 667, 667, 722, 722, 667, 611, 778,
                              722, 278, 500, 667, 556, 833, 722, 778, 667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278,
                              278, 278, 469, 556, 333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556,
                              556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584};
double helveticaWidth(const std::string& s, double size, bool bold) {
    double w = 0;
    for (unsigned char c : s) w += (c >= 32 && c < 127) ? kHelvetica[c - 32] : 556;
    return w * size / 1000.0 * (bold ? 1.06 : 1.0);
}
}  // namespace

// ------------------------------------------------------------------------------------------- SVG
SvgCanvas::SvgCanvas(double w, double h) : w_(w), h_(h) {}

void SvgCanvas::line(double x1, double y1, double x2, double y2, Rgb c, double w, bool dashed) {
    body_ += "<line x1=\"" + num(x1) + "\" y1=\"" + num(y1) + "\" x2=\"" + num(x2) + "\" y2=\"" + num(y2) + "\" stroke=\"" +
             hex(c) + "\" stroke-width=\"" + num(w) + "\"" + (dashed ? " stroke-dasharray=\"4 3\"" : "") + "/>\n";
}
void SvgCanvas::polyline(const std::vector<std::pair<double, double>>& pts, Rgb c, double w) {
    if (pts.size() < 2) return;
    body_ += "<polyline fill=\"none\" stroke=\"" + hex(c) + "\" stroke-width=\"" + num(w) + "\" stroke-linejoin=\"round\" points=\"";
    for (const auto& p : pts) body_ += num(p.first) + "," + num(p.second) + " ";
    body_ += "\"/>\n";
}
void SvgCanvas::fillRect(double x, double y, double w, double h, Rgb f) {
    if (w <= 0 || h <= 0) return;
    body_ += "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w) + "\" height=\"" + num(h) + "\" fill=\"" + hex(f) + "\"/>\n";
}
void SvgCanvas::strokeRect(double x, double y, double w, double h, Rgb c, double lw) {
    body_ += "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w) + "\" height=\"" + num(h) +
             "\" fill=\"none\" stroke=\"" + hex(c) + "\" stroke-width=\"" + num(lw) + "\"/>\n";
}
void SvgCanvas::fillCircle(double cx, double cy, double r, Rgb f, Rgb s) {
    body_ += "<circle cx=\"" + num(cx) + "\" cy=\"" + num(cy) + "\" r=\"" + num(r) + "\" fill=\"" + hex(f) + "\" stroke=\"" + hex(s) + "\"/>\n";
}
void SvgCanvas::text(double x, double y, const std::string& t, double size, Rgb c, HAlign a, bool bold, bool rotated) {
    const char* anchor = a == HAlign::Left ? "start" : a == HAlign::Center ? "middle" : "end";
    body_ += "<text x=\"" + num(x) + "\" y=\"" + num(y) + "\" font-size=\"" + num(size) + "\" fill=\"" + hex(c) +
             "\" text-anchor=\"" + anchor + "\"" + (bold ? " font-weight=\"bold\"" : "") +
             (rotated ? " transform=\"rotate(-90 " + num(x) + " " + num(y) + ")\"" : "") + ">" + xmlEscape(t) + "</text>\n";
}
std::string SvgCanvas::str() const {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + num(w_) +
           "\" height=\"" + num(h_) + "\" viewBox=\"0 0 " + num(w_) + " " + num(h_) +
           "\" font-family=\"Arial, Helvetica, 'Malgun Gothic', sans-serif\">\n<rect x=\"0\" y=\"0\" width=\"" + num(w_) +
           "\" height=\"" + num(h_) + "\" fill=\"#ffffff\"/>\n" +
           body_ + "</svg>\n";
}

// ------------------------------------------------------------------------------------------- PDF
PdfCanvas::PdfCanvas(double w, double h) : w_(w), h_(h) {}

namespace {
std::string pdfColor(Rgb c, bool stroke) {
    return num(c.r / 255.0) + " " + num(c.g / 255.0) + " " + num(c.b / 255.0) + (stroke ? " RG\n" : " rg\n");
}
}  // namespace

void PdfCanvas::line(double x1, double y1, double x2, double y2, Rgb c, double w, bool dashed) {
    ops_ += pdfColor(c, true) + num(w) + " w\n" + (dashed ? "[4 3] 0 d\n" : "[] 0 d\n") + num(x1) + " " + num(h_ - y1) + " m " +
            num(x2) + " " + num(h_ - y2) + " l S\n";
}
void PdfCanvas::polyline(const std::vector<std::pair<double, double>>& pts, Rgb c, double w) {
    if (pts.size() < 2) return;
    ops_ += pdfColor(c, true) + num(w) + " w\n[] 0 d\n1 j\n";
    for (size_t i = 0; i < pts.size(); ++i) ops_ += num(pts[i].first) + " " + num(h_ - pts[i].second) + (i ? " l\n" : " m\n");
    ops_ += "S\n";
}
void PdfCanvas::fillRect(double x, double y, double w, double h, Rgb f) {
    if (w <= 0 || h <= 0) return;
    ops_ += pdfColor(f, false) + num(x) + " " + num(h_ - y - h) + " " + num(w) + " " + num(h) + " re f\n";
}
void PdfCanvas::strokeRect(double x, double y, double w, double h, Rgb c, double lw) {
    ops_ += pdfColor(c, true) + num(lw) + " w\n[] 0 d\n" + num(x) + " " + num(h_ - y - h) + " " + num(w) + " " + num(h) + " re S\n";
}
void PdfCanvas::fillCircle(double cx, double cy, double r, Rgb f, Rgb s) {
    const double k = 0.5523 * r, y = h_ - cy;
    ops_ += pdfColor(f, false) + pdfColor(s, true) + "0.8 w\n[] 0 d\n";
    ops_ += num(cx + r) + " " + num(y) + " m\n";
    ops_ += num(cx + r) + " " + num(y + k) + " " + num(cx + k) + " " + num(y + r) + " " + num(cx) + " " + num(y + r) + " c\n";
    ops_ += num(cx - k) + " " + num(y + r) + " " + num(cx - r) + " " + num(y + k) + " " + num(cx - r) + " " + num(y) + " c\n";
    ops_ += num(cx - r) + " " + num(y - k) + " " + num(cx - k) + " " + num(y - r) + " " + num(cx) + " " + num(y - r) + " c\n";
    ops_ += num(cx + k) + " " + num(y - r) + " " + num(cx + r) + " " + num(y - k) + " " + num(cx + r) + " " + num(y) + " c\nB\n";
}
void PdfCanvas::text(double x, double y, const std::string& t, double size, Rgb c, HAlign a, bool bold, bool rotated) {
    std::string s;
    for (unsigned char ch : t) {
        if (ch == '(' || ch == ')' || ch == '\\') s += '\\', s += static_cast<char>(ch);
        else s += (ch >= 32 && ch < 127) ? static_cast<char>(ch) : '?';
    }
    const double w = helveticaWidth(t, size, bold);
    const double off = a == HAlign::Left ? 0 : a == HAlign::Center ? w / 2 : w;
    ops_ += pdfColor(c, false) + "BT\n/" + (bold ? "F2 " : "F1 ") + num(size) + " Tf\n";
    if (rotated) ops_ += "0 1 -1 0 " + num(x) + " " + num(h_ - y - off) + " Tm\n";  // runs bottom-to-top
    else ops_ += "1 0 0 1 " + num(x - off) + " " + num(h_ - y) + " Tm\n";
    ops_ += "(" + s + ") Tj\nET\n";
}
std::vector<uint8_t> PdfCanvas::bytes() const {
    std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<size_t> off;
    auto obj = [&](const std::string& body) {
        off.push_back(out.size());
        out += std::to_string(off.size()) + " 0 obj\n" + body + "\nendobj\n";
    };
    obj("<< /Type /Catalog /Pages 2 0 R >>");
    obj("<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
    obj("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + num(w_) + " " + num(h_) +
        "] /Contents 4 0 R /Resources << /Font << /F1 5 0 R /F2 6 0 R >> >> >>");
    std::string content = "1 1 1 rg 0 0 " + num(w_) + " " + num(h_) + " re f\n" + ops_;
    obj("<< /Length " + std::to_string(content.size()) + " >>\nstream\n" + content + "\nendstream");
    obj("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>");
    obj("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>");
    const size_t xref = out.size();
    out += "xref\n0 " + std::to_string(off.size() + 1) + "\n0000000000 65535 f \n";
    for (size_t o : off) {
        char b[24];
        std::snprintf(b, sizeof b, "%010zu 00000 n \n", o);
        out += b;
    }
    out += "trailer\n<< /Size " + std::to_string(off.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
    return std::vector<uint8_t>(out.begin(), out.end());
}

// ------------------------------------------------------------------------------------------- EMF
#ifdef _WIN32
struct EmfCanvas::Impl {
    HDC dc = nullptr;
    double scale = 10.0;  // logical units per point
    int X(double v) const { return static_cast<int>(std::lround(v * scale)); }
    void withPen(Rgb c, double w, bool dashed, const std::function<void()>& f) {
        LOGBRUSH lb{BS_SOLID, RGB(c.r, c.g, c.b), 0};
        DWORD style = PS_GEOMETRIC | (dashed ? PS_DASH : PS_SOLID) | PS_ENDCAP_ROUND | PS_JOIN_ROUND;
        HPEN pen = ExtCreatePen(style, std::max(1, X(w)), &lb, 0, nullptr);
        HGDIOBJ old = SelectObject(dc, pen);
        HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        f();
        SelectObject(dc, oldBrush);
        SelectObject(dc, old);
        DeleteObject(pen);
    }
};

EmfCanvas::EmfCanvas(double w, double h, const fs::path& file) : d_(std::make_unique<Impl>()), w_(w), h_(h) {
    HDC ref = GetDC(nullptr);
    const double mmW = w / 72.0 * 25.4, mmH = h / 72.0 * 25.4;
    RECT frame{0, 0, static_cast<LONG>(mmW * 100), static_cast<LONG>(mmH * 100)};  // .01 mm
    d_->dc = CreateEnhMetaFileW(ref, file.wstring().c_str(), &frame, L"fpeval\0chart\0\0");
    if (d_->dc) {
        const double pxPerMmX = double(GetDeviceCaps(ref, HORZRES)) / GetDeviceCaps(ref, HORZSIZE);
        const double pxPerMmY = double(GetDeviceCaps(ref, VERTRES)) / GetDeviceCaps(ref, VERTSIZE);
        SetMapMode(d_->dc, MM_ANISOTROPIC);
        SetWindowExtEx(d_->dc, d_->X(w), d_->X(h), nullptr);
        SetViewportExtEx(d_->dc, static_cast<int>(mmW * pxPerMmX), static_cast<int>(mmH * pxPerMmY), nullptr);
        SetBkMode(d_->dc, TRANSPARENT);
        HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));
        RECT all{0, 0, d_->X(w), d_->X(h)};
        FillRect(d_->dc, &all, white);
        DeleteObject(white);
    }
    ReleaseDC(nullptr, ref);
}
EmfCanvas::~EmfCanvas() { finish(); }
bool EmfCanvas::ok() const { return d_->dc != nullptr; }
bool EmfCanvas::finish() {
    if (!d_->dc) return false;
    HENHMETAFILE mf = CloseEnhMetaFile(d_->dc);
    d_->dc = nullptr;
    if (!mf) return false;
    DeleteEnhMetaFile(mf);
    return true;
}
void EmfCanvas::line(double x1, double y1, double x2, double y2, Rgb c, double w, bool dashed) {
    if (!d_->dc) return;
    d_->withPen(c, w, dashed, [&] {
        MoveToEx(d_->dc, d_->X(x1), d_->X(y1), nullptr);
        LineTo(d_->dc, d_->X(x2), d_->X(y2));
    });
}
void EmfCanvas::polyline(const std::vector<std::pair<double, double>>& pts, Rgb c, double w) {
    if (!d_->dc || pts.size() < 2) return;
    std::vector<POINT> p;
    for (const auto& q : pts) p.push_back({d_->X(q.first), d_->X(q.second)});
    d_->withPen(c, w, false, [&] { Polyline(d_->dc, p.data(), static_cast<int>(p.size())); });
}
void EmfCanvas::fillRect(double x, double y, double w, double h, Rgb f) {
    if (!d_->dc || w <= 0 || h <= 0) return;
    HBRUSH b = CreateSolidBrush(RGB(f.r, f.g, f.b));
    RECT r{d_->X(x), d_->X(y), d_->X(x + w), d_->X(y + h)};
    FillRect(d_->dc, &r, b);
    DeleteObject(b);
}
void EmfCanvas::strokeRect(double x, double y, double w, double h, Rgb c, double lw) {
    if (!d_->dc) return;
    d_->withPen(c, lw, false, [&] { Rectangle(d_->dc, d_->X(x), d_->X(y), d_->X(x + w), d_->X(y + h)); });
}
void EmfCanvas::fillCircle(double cx, double cy, double r, Rgb f, Rgb s) {
    if (!d_->dc) return;
    HBRUSH b = CreateSolidBrush(RGB(f.r, f.g, f.b));
    HPEN p = CreatePen(PS_SOLID, std::max(1, d_->X(0.8)), RGB(s.r, s.g, s.b));
    HGDIOBJ ob = SelectObject(d_->dc, b), op = SelectObject(d_->dc, p);
    Ellipse(d_->dc, d_->X(cx - r), d_->X(cy - r), d_->X(cx + r), d_->X(cy + r));
    SelectObject(d_->dc, ob);
    SelectObject(d_->dc, op);
    DeleteObject(b);
    DeleteObject(p);
}
void EmfCanvas::text(double x, double y, const std::string& t, double size, Rgb c, HAlign a, bool bold, bool rotated) {
    if (!d_->dc) return;
    std::wstring w = utf8ToWide(t);
    HFONT f = CreateFontW(-d_->X(size), 0, rotated ? 900 : 0, rotated ? 900 : 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Arial");
    HGDIOBJ of = SelectObject(d_->dc, f);
    SetTextColor(d_->dc, RGB(c.r, c.g, c.b));
    SetTextAlign(d_->dc, TA_BASELINE | (a == HAlign::Left ? TA_LEFT : a == HAlign::Center ? TA_CENTER : TA_RIGHT));
    TextOutW(d_->dc, d_->X(x), d_->X(y), w.c_str(), static_cast<int>(w.size()));
    SelectObject(d_->dc, of);
    DeleteObject(f);
}
#else
struct EmfCanvas::Impl {};
EmfCanvas::EmfCanvas(double w, double h, const fs::path&) : d_(std::make_unique<Impl>()), w_(w), h_(h) {}
EmfCanvas::~EmfCanvas() = default;
bool EmfCanvas::ok() const { return false; }
bool EmfCanvas::finish() { return false; }
void EmfCanvas::line(double, double, double, double, Rgb, double, bool) {}
void EmfCanvas::polyline(const std::vector<std::pair<double, double>>&, Rgb, double) {}
void EmfCanvas::fillRect(double, double, double, double, Rgb) {}
void EmfCanvas::strokeRect(double, double, double, double, Rgb, double) {}
void EmfCanvas::fillCircle(double, double, double, Rgb, Rgb) {}
void EmfCanvas::text(double, double, const std::string&, double, Rgb, HAlign, bool, bool) {}
#endif

// ------------------------------------------------------------------------------------------- charts
const char* chartFileStem(ChartKind k) {
    switch (k) {
        case ChartKind::Det: return "det_curve";
        case ChartKind::ScoreDistribution: return "score_distribution";
        case ChartKind::ErrorRates: return "fmr_fnmr";
        case ChartKind::Roc: return "roc_curve";
    }
    return "chart";
}

namespace {
const Rgb kBlack{0, 0, 0}, kAxis{60, 60, 60}, kGrid{225, 225, 225}, kGridMajor{200, 200, 200};
const Rgb kBlue{20, 70, 200}, kRed{220, 40, 40}, kGreen{30, 140, 50};
const Rgb kGenFill{102, 187, 106}, kImpFill{239, 108, 108}, kOverlap{170, 120, 80};

struct Frame {
    double x0, y0, x1, y1;  // plot area (canvas coordinates; y0 top)
};

std::string pct(double v, int d = 2) { return std::isnan(v) ? "N/A" : formatDouble(100.0 * v, d) + "%"; }

void titleAndFrame(Canvas& c, const Frame& f, const std::string& title) {
    c.text((f.x0 + f.x1) / 2, f.y0 - 12, title, 13, kBlack, HAlign::Center, true);
    c.strokeRect(f.x0, f.y0, f.x1 - f.x0, f.y1 - f.y0, kAxis, 1);
}

std::string decadeLabel(int e) {
    if (e == 0) return "1";
    if (e == -1) return "0.1";
    return "1e" + std::to_string(e);
}

void drawDet(Canvas& c, const Metrics& m, const ChartStyle& st) {
    const Frame f{70, 40, c.width() - 25, c.height() - 55};
    const double nI = std::max<double>(1, double(m.nI)), nG = std::max<double>(1, double(m.nG));
    // one decade below the smallest non-zero FMR (1/N_I), at least down to 1e-4
    const int ex0 = std::max(-6, std::min(-4, static_cast<int>(std::floor(std::log10(1.0 / nI))) - 1));
    const int ey0 = std::max(-5, std::min(-2, static_cast<int>(std::floor(std::log10(1.0 / nG)))));
    auto X = [&](double v) {
        double l = std::log10(std::max(v, std::pow(10.0, ex0)));
        return f.x0 + (l - ex0) / (0 - ex0) * (f.x1 - f.x0);
    };
    auto Y = [&](double v) {
        double l = std::log10(std::max(v, std::pow(10.0, ey0)));
        return f.y1 - (l - ey0) / (0 - ey0) * (f.y1 - f.y0);
    };
    // grid
    for (int e = ex0; e < 0; ++e)
        for (int k = 2; k <= 9; ++k) c.line(X(k * std::pow(10.0, e)), f.y0, X(k * std::pow(10.0, e)), f.y1, kGrid, 0.5);
    for (int e = ey0; e < 0; ++e)
        for (int k = 2; k <= 9; ++k) c.line(f.x0, Y(k * std::pow(10.0, e)), f.x1, Y(k * std::pow(10.0, e)), kGrid, 0.5);
    for (int e = ex0; e <= 0; ++e) {
        c.line(X(std::pow(10.0, e)), f.y0, X(std::pow(10.0, e)), f.y1, kGridMajor, 0.8);
        c.text(X(std::pow(10.0, e)), f.y1 + 16, decadeLabel(e), 10, kAxis, HAlign::Center);
    }
    for (int e = ey0; e <= 0; ++e) {
        c.line(f.x0, Y(std::pow(10.0, e)), f.x1, Y(std::pow(10.0, e)), kGridMajor, 0.8);
        c.text(f.x0 - 6, Y(std::pow(10.0, e)) + 4, decadeLabel(e), 10, kAxis, HAlign::Right);
    }
    // EER diagonal
    const double dmin = std::pow(10.0, std::max(ex0, ey0));
    c.line(X(dmin), Y(dmin), X(1), Y(1), Rgb{120, 120, 120}, 0.8);
    // operating-point lines
    struct Op { double fmr; const char* name; const OperatingPoint* p; };
    const Op ops[] = {{1e-2, "FMR100", &m.fmr100}, {1e-3, "FMR1000", &m.fmr1000}, {1e-4, "FMR10000", &m.fmr10000}};
    for (const auto& op : ops) {
        if (std::log10(op.fmr) < ex0) continue;
        c.line(X(op.fmr), f.y0, X(op.fmr), f.y1, Rgb{40, 40, 40}, 1.0);
        c.text(X(op.fmr) - 4, f.y0 + 6, op.name, 8.5, kAxis, HAlign::Right, false, true);
    }
    // curve: (FMR, FNMR) over thresholds, ordered by FMR
    std::vector<std::pair<double, double>> pts;
    for (auto it = m.curve.rbegin(); it != m.curve.rend(); ++it) {
        if (std::isnan(it->fmr) || std::isnan(it->fnmr)) continue;
        pts.push_back({X(it->fmr), Y(it->fnmr)});
    }
    c.polyline(pts, kBlue, 1.8);
    for (const auto& op : ops) {
        if (std::log10(op.fmr) < ex0 || !op.p->defined()) continue;
        const double x = X(op.fmr), y = Y(op.p->value);
        c.fillRect(x - 3.5, y - 3.5, 7, 7, kBlue);
        c.strokeRect(x - 3.5, y - 3.5, 7, 7, kBlack, 0.8);
        c.text(x + 6, y - 6, std::string(op.name) + " " + pct(op.p->value), 9, kBlack, HAlign::Left);
    }
    if (!std::isnan(m.eer.eer) && m.eer.eer > 0) {
        const double x = X(m.eer.eer), y = Y(m.eer.eer);
        c.fillRect(x - 3.5, y - 3.5, 7, 7, kBlue);
        c.strokeRect(x - 3.5, y - 3.5, 7, 7, kBlack, 0.8);
        c.text(x + 6, y + 13, "EER " + pct(m.eer.eer), 9, kBlack, HAlign::Left);
    }
    titleAndFrame(c, f, "DET Curve" + (st.subtitle.empty() ? std::string() : " - " + st.subtitle));
    c.text((f.x0 + f.x1) / 2, c.height() - 18, "FMR (False Match Rate)", 11, kBlack, HAlign::Center);
    c.text(22, (f.y0 + f.y1) / 2, "FNMR (False Non-Match Rate)", 11, kBlack, HAlign::Center, false, true);
}

void drawDistribution(Canvas& c, const Metrics& m, const ChartStyle& st) {
    const Frame f{70, 40, c.width() - 25, c.height() - 55};
    const int B = std::max(10, st.histogramBins);
    double lo = 0, hi = 1;
    for (double s : m.genuineScores) lo = std::min(lo, s), hi = std::max(hi, s);
    for (double s : m.impostorScores) lo = std::min(lo, s), hi = std::max(hi, s);
    std::vector<double> hg(B, 0), hiH(B, 0);
    auto bin = [&](double s) { return std::clamp(static_cast<int>((s - lo) / (hi - lo) * B), 0, B - 1); };
    for (double s : m.genuineScores) hg[bin(s)] += 1.0 / m.genuineScores.size();
    for (double s : m.impostorScores) hiH[bin(s)] += 1.0 / m.impostorScores.size();
    double top = 1e-9;
    for (int i = 0; i < B; ++i) top = std::max({top, hg[i], hiH[i]});
    top *= 1.08;
    auto X = [&](double v) { return f.x0 + (v - lo) / (hi - lo) * (f.x1 - f.x0); };
    auto Y = [&](double frac) { return f.y1 - frac / top * (f.y1 - f.y0); };
    for (int k = 1; k <= 4; ++k) c.line(f.x0, Y(top / 1.08 * k / 4), f.x1, Y(top / 1.08 * k / 4), kGrid, 0.6);
    for (int k = 0; k <= 10; ++k) {
        const double v = lo + (hi - lo) * k / 10.0;
        c.text(X(v), f.y1 + 16, formatDouble(v, 1), 10, kAxis, HAlign::Center);
    }
    for (int k = 0; k <= 4; ++k)
        c.text(f.x0 - 6, Y(top / 1.08 * k / 4) + 4, formatDouble(100.0 * top / 1.08 * k / 4, 1) + "%", 9.5, kAxis, HAlign::Right);
    // bars: the overlap of the two distributions is painted in a mixed colour (no transparency needed)
    for (int i = 0; i < B; ++i) {
        const double x0 = X(lo + (hi - lo) * i / B), x1 = X(lo + (hi - lo) * (i + 1) / B);
        const double ov = std::min(hg[i], hiH[i]), mx = std::max(hg[i], hiH[i]);
        if (mx > ov) c.fillRect(x0, Y(mx), x1 - x0, Y(ov) - Y(mx), hg[i] > hiH[i] ? kGenFill : kImpFill);
        if (ov > 0) c.fillRect(x0, Y(ov), x1 - x0, f.y1 - Y(ov), kOverlap);
    }
    // legend
    const double lx = f.x0 + 12, ly = f.y0 + 12;
    c.fillRect(lx, ly, 22, 10, kGenFill);
    c.text(lx + 28, ly + 9, "Genuine (n=" + std::to_string(m.genuineScores.size()) + ")", 10, kBlack, HAlign::Left);
    c.fillRect(lx, ly + 16, 22, 10, kImpFill);
    c.text(lx + 28, ly + 25, "Impostor (n=" + std::to_string(m.impostorScores.size()) + ")", 10, kBlack, HAlign::Left);
    c.fillRect(lx, ly + 32, 22, 10, kOverlap);
    c.text(lx + 28, ly + 41, "Overlap", 10, kBlack, HAlign::Left);
    titleAndFrame(c, f, "Score Distribution" + (st.subtitle.empty() ? std::string() : " - " + st.subtitle));
    c.text((f.x0 + f.x1) / 2, c.height() - 18, "Similarity score", 11, kBlack, HAlign::Center);
    c.text(20, (f.y0 + f.y1) / 2, "Relative frequency (per class)", 11, kBlack, HAlign::Center, false, true);
}

void drawRoc(Canvas& c, const Metrics& m, const ChartStyle& st) {
    // ROC: genuine acceptance rate (1 - FNMR) against FMR, FMR on a log axis
    const Frame f{70, 40, c.width() - 25, c.height() - 55};
    const double nI = std::max<double>(1, double(m.nI));
    const int ex0 = std::max(-6, std::min(-4, static_cast<int>(std::floor(std::log10(1.0 / nI))) - 1));
    auto X = [&](double v) {
        double l = std::log10(std::max(v, std::pow(10.0, ex0)));
        return f.x0 + (l - ex0) / (0 - ex0) * (f.x1 - f.x0);
    };
    auto Y = [&](double gar) { return f.y1 - std::clamp(gar, 0.0, 1.0) * (f.y1 - f.y0); };
    for (int e = ex0; e < 0; ++e)
        for (int k = 2; k <= 9; ++k) c.line(X(k * std::pow(10.0, e)), f.y0, X(k * std::pow(10.0, e)), f.y1, kGrid, 0.5);
    for (int e = ex0; e <= 0; ++e) {
        c.line(X(std::pow(10.0, e)), f.y0, X(std::pow(10.0, e)), f.y1, kGridMajor, 0.8);
        c.text(X(std::pow(10.0, e)), f.y1 + 16, decadeLabel(e), 10, kAxis, HAlign::Center);
    }
    for (int k = 0; k <= 10; ++k) {
        c.line(f.x0, Y(k / 10.0), f.x1, Y(k / 10.0), k % 5 ? kGrid : kGridMajor, k % 5 ? 0.5 : 0.8);
        if (k % 2 == 0) c.text(f.x0 - 6, Y(k / 10.0) + 4, std::to_string(k * 10) + "%", 10, kAxis, HAlign::Right);
    }
    std::vector<std::pair<double, double>> pts;
    for (auto it = m.curve.rbegin(); it != m.curve.rend(); ++it)
        if (!std::isnan(it->fmr) && !std::isnan(it->fnmr)) pts.push_back({X(it->fmr), Y(1.0 - it->fnmr)});
    c.polyline(pts, kBlue, 1.8);
    struct Op { double fmr; const char* name; const OperatingPoint* p; };
    const Op ops[] = {{1e-2, "FMR100", &m.fmr100}, {1e-3, "FMR1000", &m.fmr1000}};
    for (const auto& op : ops) {
        if (std::log10(op.fmr) < ex0 || !op.p->defined()) continue;
        const double x = X(op.fmr), y = Y(1.0 - op.p->value);
        c.fillCircle(x, y, 3.5, kBlue, kBlack);
        c.text(x + 6, y + 14, std::string("GAR ") + pct(1.0 - op.p->value) + " @ FMR " + (op.fmr == 1e-2 ? "1%" : "0.1%"), 9, kBlack, HAlign::Left);
    }
    titleAndFrame(c, f, "ROC Curve" + (st.subtitle.empty() ? std::string() : " - " + st.subtitle));
    c.text((f.x0 + f.x1) / 2, c.height() - 18, "FMR (False Match Rate)", 11, kBlack, HAlign::Center);
    c.text(22, (f.y0 + f.y1) / 2, "GAR = 1 - FNMR", 11, kBlack, HAlign::Center, false, true);
}

void drawErrorRates(Canvas& c, const Metrics& m, const ChartStyle& st) {
    const Frame f{70, 40, c.width() - 25, c.height() - 55};
    double lo = 0, hi = 1;
    for (const auto& p : m.curve) lo = std::min(lo, p.t), hi = std::max(hi, std::min(p.t, 1.0e6));
    auto X = [&](double t) { return f.x0 + (std::clamp(t, lo, hi) - lo) / (hi - lo) * (f.x1 - f.x0); };
    auto Y = [&](double r) { return f.y1 - r * (f.y1 - f.y0); };
    for (int k = 0; k <= 5; ++k) {
        c.line(f.x0, Y(k / 5.0), f.x1, Y(k / 5.0), kGrid, 0.6);
        c.text(f.x0 - 6, Y(k / 5.0) + 4, std::to_string(k * 20) + "%", 10, kAxis, HAlign::Right);
    }
    for (int k = 0; k <= 10; ++k) c.text(X(lo + (hi - lo) * k / 10.0), f.y1 + 16, formatDouble(lo + (hi - lo) * k / 10.0, 1), 10, kAxis, HAlign::Center);
    // step curves: FMR(t)/FNMR(t) are constant between consecutive thresholds
    std::vector<std::pair<double, double>> pf, pn;
    double prevF = std::nan(""), prevN = std::nan("");
    auto clampRate = [](double v) { return std::clamp(v, 0.0, 1.0); };
    if (!m.curve.empty()) {
        pf.push_back({X(lo), Y(1.0 * m.nIOk / std::max<size_t>(1, m.nI))});
        pn.push_back({X(lo), Y(clampRate(m.curve.front().fnmr))});
    }
    for (const auto& p : m.curve) {
        if (!std::isnan(prevF)) pf.push_back({X(p.t), Y(prevF)});
        if (!std::isnan(prevN)) pn.push_back({X(p.t), Y(prevN)});
        pf.push_back({X(p.t), Y(clampRate(p.fmr))});
        pn.push_back({X(p.t), Y(clampRate(p.fnmr))});
        prevF = clampRate(p.fmr), prevN = clampRate(p.fnmr);
    }
    if (!m.curve.empty()) {
        pf.push_back({X(hi), Y(prevF)});
        pn.push_back({X(hi), Y(prevN)});
    }
    c.polyline(pf, kRed, 1.8);
    c.polyline(pn, kGreen, 1.8);
    if (!std::isnan(m.eer.eer)) {
        const double t = m.eer.threshold();
        c.line(X(t), f.y0, X(t), f.y1, Rgb{110, 110, 110}, 1, true);
        c.fillCircle(X(t), Y(m.eer.eer), 4, kBlack, kBlack);
    }
    // legend: middle left, where FMR is ~100 % and FNMR ~0 % for any usable matcher
    const double lx = f.x0 + 18, ly = Y(0.45);
    c.fillRect(lx - 6, ly - 4, 175, 54, Rgb{255, 255, 255});
    c.strokeRect(lx - 6, ly - 4, 175, 54, kGridMajor, 0.8);
    c.line(lx, ly + 6, lx + 22, ly + 6, kRed, 1.8);
    c.text(lx + 28, ly + 10, "FMR(t)", 10, kBlack, HAlign::Left);
    c.line(lx, ly + 22, lx + 22, ly + 22, kGreen, 1.8);
    c.text(lx + 28, ly + 26, "FNMR(t)", 10, kBlack, HAlign::Left);
    c.fillCircle(lx + 11, ly + 38, 3.5, kBlack, kBlack);
    c.text(lx + 28, ly + 42, "EER=" + pct(m.eer.eer) + " @ t=" + formatDouble(m.eer.threshold(), 4), 10, kBlack, HAlign::Left);
    titleAndFrame(c, f, "FMR(t) and FNMR(t)" + (st.subtitle.empty() ? std::string() : " - " + st.subtitle));
    c.text((f.x0 + f.x1) / 2, c.height() - 18, "Threshold t", 11, kBlack, HAlign::Center);
    c.text(22, (f.y0 + f.y1) / 2, "Error rate", 11, kBlack, HAlign::Center, false, true);
}
}  // namespace

void drawChart(Canvas& c, ChartKind kind, const Metrics& m, const ChartStyle& style) {
    switch (kind) {
        case ChartKind::Det: drawDet(c, m, style); break;
        case ChartKind::ScoreDistribution: drawDistribution(c, m, style); break;
        case ChartKind::ErrorRates: drawErrorRates(c, m, style); break;
        case ChartKind::Roc: drawRoc(c, m, style); break;
    }
}

std::string chartSvg(ChartKind kind, const Metrics& m, const ChartStyle& style, double w, double h) {
    SvgCanvas c(w, h);
    drawChart(c, kind, m, style);
    return c.str();
}

std::vector<uint8_t> chartPdf(ChartKind kind, const Metrics& m, const ChartStyle& style, double w, double h) {
    PdfCanvas c(w, h);
    drawChart(c, kind, m, style);
    return c.bytes();
}

bool chartEmf(ChartKind kind, const Metrics& m, const ChartStyle& style, const fs::path& file, double w, double h) {
    EmfCanvas c(w, h, file);
    if (!c.ok()) return false;
    drawChart(c, kind, m, style);
    return c.finish();
}

}  // namespace fpe

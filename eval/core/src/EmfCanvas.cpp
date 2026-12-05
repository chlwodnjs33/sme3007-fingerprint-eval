#include "eval/EmfCanvas.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <functional>

#include "eval/Errors.h"

namespace fpe {

// GDI 장치와 좌표 변환 (1 포인트 = 10 논리 단위)
class EmfCanvas::Gdi {
public:
    HDC dc = nullptr;

    int toUnits(double points) const { return static_cast<int>(std::lround(points * 10.0)); }

    // 펜을 골라 선을 그린 뒤 원래대로 되돌린다
    void withPen(Rgb c, double width, bool dashed, const std::function<void()>& draw) {
        LOGBRUSH brush{BS_SOLID, RGB(c.r, c.g, c.b), 0};
        const DWORD style = PS_GEOMETRIC | (dashed ? PS_DASH : PS_SOLID) | PS_ENDCAP_ROUND | PS_JOIN_ROUND;
        HPEN pen = ExtCreatePen(style, std::max(1, toUnits(width)), &brush, 0, nullptr);
        HGDIOBJ oldPen = SelectObject(dc, pen);
        HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        draw();
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
    }
};

EmfCanvas::EmfCanvas(double width, double height, const fs::path& file)
    : m_gdi(std::make_unique<Gdi>()), m_width(width), m_height(height), m_file(file) {
    HDC screen = GetDC(nullptr);
    const double mmW = width / 72.0 * 25.4, mmH = height / 72.0 * 25.4;
    RECT frame{0, 0, static_cast<LONG>(mmW * 100), static_cast<LONG>(mmH * 100)};  // 0.01 mm 단위
    m_gdi->dc = CreateEnhMetaFileW(screen, file.wstring().c_str(), &frame, L"fpeval\0chart\0\0");
    if (m_gdi->dc) {
        const double pxPerMmX = double(GetDeviceCaps(screen, HORZRES)) / GetDeviceCaps(screen, HORZSIZE);
        const double pxPerMmY = double(GetDeviceCaps(screen, VERTRES)) / GetDeviceCaps(screen, VERTSIZE);
        SetMapMode(m_gdi->dc, MM_ANISOTROPIC);
        SetWindowExtEx(m_gdi->dc, m_gdi->toUnits(width), m_gdi->toUnits(height), nullptr);
        SetViewportExtEx(m_gdi->dc, static_cast<int>(mmW * pxPerMmX), static_cast<int>(mmH * pxPerMmY), nullptr);
        SetBkMode(m_gdi->dc, TRANSPARENT);
        HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));
        RECT all{0, 0, m_gdi->toUnits(width), m_gdi->toUnits(height)};
        FillRect(m_gdi->dc, &all, white);
        DeleteObject(white);
    }
    ReleaseDC(nullptr, screen);
    if (!m_gdi->dc) throw ReportError("cannot create " + toUtf8(file));
}

EmfCanvas::~EmfCanvas() {
    // 소멸자에서는 예외를 던지지 않는다: finish()를 부르지 않았으면 조용히 닫기만 한다
    if (m_gdi->dc) DeleteEnhMetaFile(CloseEnhMetaFile(m_gdi->dc));
}

void EmfCanvas::finish() {
    if (!m_gdi->dc) return;
    HENHMETAFILE metafile = CloseEnhMetaFile(m_gdi->dc);
    m_gdi->dc = nullptr;
    if (!metafile) throw ReportError("cannot write " + toUtf8(m_file));
    DeleteEnhMetaFile(metafile);
}

void EmfCanvas::line(double x1, double y1, double x2, double y2, Rgb c, double w, bool dashed) {
    Gdi& g = *m_gdi;
    g.withPen(c, w, dashed, [&] {
        MoveToEx(g.dc, g.toUnits(x1), g.toUnits(y1), nullptr);
        LineTo(g.dc, g.toUnits(x2), g.toUnits(y2));
    });
}

void EmfCanvas::polyline(const std::vector<Point>& points, Rgb c, double w, bool dashed) {
    if (points.size() < 2) return;
    Gdi& g = *m_gdi;
    std::vector<POINT> units;
    for (const Point& p : points) units.push_back({g.toUnits(p.x), g.toUnits(p.y)});
    g.withPen(c, w, dashed, [&] { Polyline(g.dc, units.data(), static_cast<int>(units.size())); });
}

void EmfCanvas::fillRect(double x, double y, double w, double h, Rgb fill) {
    if (w <= 0 || h <= 0) return;
    Gdi& g = *m_gdi;
    HBRUSH brush = CreateSolidBrush(RGB(fill.r, fill.g, fill.b));
    RECT r{g.toUnits(x), g.toUnits(y), g.toUnits(x + w), g.toUnits(y + h)};
    FillRect(g.dc, &r, brush);
    DeleteObject(brush);
}

void EmfCanvas::strokeRect(double x, double y, double w, double h, Rgb c, double lineWidth) {
    Gdi& g = *m_gdi;
    g.withPen(c, lineWidth, false, [&] { Rectangle(g.dc, g.toUnits(x), g.toUnits(y), g.toUnits(x + w), g.toUnits(y + h)); });
}

void EmfCanvas::fillCircle(double cx, double cy, double r, Rgb fill, Rgb stroke) {
    Gdi& g = *m_gdi;
    HBRUSH brush = CreateSolidBrush(RGB(fill.r, fill.g, fill.b));
    HPEN pen = CreatePen(PS_SOLID, std::max(1, g.toUnits(0.8)), RGB(stroke.r, stroke.g, stroke.b));
    HGDIOBJ oldBrush = SelectObject(g.dc, brush), oldPen = SelectObject(g.dc, pen);
    Ellipse(g.dc, g.toUnits(cx - r), g.toUnits(cy - r), g.toUnits(cx + r), g.toUnits(cy + r));
    SelectObject(g.dc, oldBrush);
    SelectObject(g.dc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void EmfCanvas::text(double x, double y, const std::string& t, double size, Rgb c, HAlign align, bool bold, bool rotated) {
    Gdi& g = *m_gdi;
    const std::wstring wide = utf8ToWide(t);
    HFONT font = CreateFontW(-g.toUnits(size), 0, rotated ? 900 : 0, rotated ? 900 : 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE,
                             FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Arial");
    HGDIOBJ oldFont = SelectObject(g.dc, font);
    SetTextColor(g.dc, RGB(c.r, c.g, c.b));
    SetTextAlign(g.dc, TA_BASELINE | (align == HAlign::Left ? TA_LEFT : align == HAlign::Center ? TA_CENTER : TA_RIGHT));
    TextOutW(g.dc, g.toUnits(x), g.toUnits(y), wide.c_str(), static_cast<int>(wide.size()));
    SelectObject(g.dc, oldFont);
    DeleteObject(font);
}

}  // namespace fpe

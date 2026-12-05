// Windows 확장 메타파일(EMF, 벡터 그림)을 만드는 Canvas. Word 리포트(.docx)에 그래프를 넣을 때 쓴다.
#pragma once
#include <memory>

#include "eval/Canvas.h"
#include "eval/Util.h"

namespace fpe {

class EmfCanvas final : public Canvas {
public:
    EmfCanvas(double width, double height, const fs::path& file);  // 파일을 만들 수 없으면 ReportError
    ~EmfCanvas() override;
    EmfCanvas(const EmfCanvas&) = delete;
    EmfCanvas& operator=(const EmfCanvas&) = delete;

    void finish();  // 파일을 닫아 완성한다 (실패하면 ReportError)

    double width() const override { return m_width; }
    double height() const override { return m_height; }
    void line(double x1, double y1, double x2, double y2, Rgb color, double width, bool dashed) override;
    void polyline(const std::vector<Point>& points, Rgb color, double width, bool dashed) override;
    void fillRect(double x, double y, double w, double h, Rgb fill) override;
    void strokeRect(double x, double y, double w, double h, Rgb color, double lineWidth) override;
    void fillCircle(double cx, double cy, double r, Rgb fill, Rgb stroke) override;
    void text(double x, double y, const std::string& utf8, double size, Rgb color, HAlign align, bool bold, bool rotated) override;

private:
    class Gdi;                   // Win32 GDI 장치(HDC)를 다루는 내부 클래스
    std::unique_ptr<Gdi> m_gdi;  // [pimpl] windows.h를 헤더에 노출하지 않는다
    double m_width, m_height;
    fs::path m_file;
};

}  // namespace fpe

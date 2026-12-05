// 한 쪽짜리 PDF 문서를 만드는 Canvas (그래프를 PDF 파일로 따로 저장할 때).
// 내장 Helvetica 글꼴만 쓰므로 글자는 ASCII여야 한다 (그래프 글자는 모두 영문).
#pragma once
#include <cstdint>

#include "eval/Canvas.h"

namespace fpe {

class PdfCanvas final : public Canvas {
public:
    PdfCanvas(double width, double height);  // 단위: 포인트 (1/72 인치)

    double width() const override { return m_width; }
    double height() const override { return m_height; }
    void line(double x1, double y1, double x2, double y2, Rgb color, double width, bool dashed) override;
    void polyline(const std::vector<Point>& points, Rgb color, double width, bool dashed) override;
    void fillRect(double x, double y, double w, double h, Rgb fill) override;
    void strokeRect(double x, double y, double w, double h, Rgb color, double lineWidth) override;
    void fillCircle(double cx, double cy, double r, Rgb fill, Rgb stroke) override;
    void text(double x, double y, const std::string& utf8, double size, Rgb color, HAlign align, bool bold, bool rotated) override;

    std::vector<uint8_t> document() const;  // 완성된 PDF 파일 내용

private:
    double flipY(double y) const { return m_height - y; }  // PDF는 아래쪽이 y = 0

    double m_width, m_height;
    std::string m_operators;  // 페이지 그리기 명령
};

}  // namespace fpe

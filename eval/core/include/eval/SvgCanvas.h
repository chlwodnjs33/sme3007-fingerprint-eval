// SVG(웹 표준 벡터 그림) 문서를 만드는 Canvas.
#pragma once
#include "eval/Canvas.h"

namespace fpe {

class SvgCanvas final : public Canvas {
public:
    SvgCanvas(double width, double height);

    double width() const override { return m_width; }
    double height() const override { return m_height; }
    void line(double x1, double y1, double x2, double y2, Rgb color, double width, bool dashed) override;
    void polyline(const std::vector<Point>& points, Rgb color, double width, bool dashed) override;
    void fillRect(double x, double y, double w, double h, Rgb fill) override;
    void strokeRect(double x, double y, double w, double h, Rgb color, double lineWidth) override;
    void fillCircle(double cx, double cy, double r, Rgb fill, Rgb stroke) override;
    void text(double x, double y, const std::string& utf8, double size, Rgb color, HAlign align, bool bold, bool rotated) override;

    std::string document() const;  // 완성된 <svg> 문서

private:
    double m_width, m_height;
    std::string m_body;  // 지금까지 그린 요소들
};

// 그림 좌표용 숫자 표기: 소수 둘째 자리까지, 끝의 0은 지운다 ("12.5", "3")
std::string svgNumber(double value);

}  // namespace fpe

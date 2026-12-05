// 그림 그리기 인터페이스.
//
// [인터페이스 클래스] 데이터 멤버 없이 순수 가상 함수와 가상 소멸자만 가진 추상 클래스.
// 그래프(Chart)는 Canvas에만 그리므로, 같은 그리기 코드로 SVG·PDF·EMF 세 가지 벡터 파일을 만든다.
//
//   Canvas ─┬ SvgCanvas  (HTML 리포트, 화면 표시)
//           ├ PdfCanvas  (별도 저장용 PDF)
//           └ EmfCanvas  (Word 리포트에 넣는 Windows 벡터 그림)
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fpe {

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
};

struct Point {
    double x = 0, y = 0;
};

enum class HAlign { Left, Center, Right };

class Canvas {
public:
    virtual ~Canvas() = default;
    virtual double width() const = 0;
    virtual double height() const = 0;
    virtual void line(double x1, double y1, double x2, double y2, Rgb color, double width, bool dashed = false) = 0;
    virtual void polyline(const std::vector<Point>& points, Rgb color, double width, bool dashed = false) = 0;
    virtual void fillRect(double x, double y, double w, double h, Rgb fill) = 0;
    virtual void strokeRect(double x, double y, double w, double h, Rgb color, double lineWidth) = 0;
    virtual void fillCircle(double cx, double cy, double r, Rgb fill, Rgb stroke) = 0;
    // (x, y)는 글자의 기준선 위치. rotated면 아래에서 위로 세로 글자
    virtual void text(double x, double y, const std::string& utf8, double size, Rgb color, HAlign align, bool bold = false,
                      bool rotated = false) = 0;
};

}  // namespace fpe

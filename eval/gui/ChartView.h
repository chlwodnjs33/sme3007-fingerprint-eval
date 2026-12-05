// SVG 문서(평가 엔진이 만든 그래프)를 비율을 유지하며 그린다. 두 번 클릭하면 큰 창으로 연다.
//
// [상속 + 가상 함수 재정의] QWidget을 상속하고, Qt가 부르는 paintEvent / 크기 함수들을 재정의한다.
#pragma once
#include <QSvgRenderer>
#include <QWidget>

class ChartView : public QWidget {
    Q_OBJECT
public:
    explicit ChartView(QWidget* parent = nullptr);
    void setSvg(const QByteArray& svg);
    void clear();
    // Qt 레이아웃이 부르는 함수들을 바꿔 4:3 비율을 유지한다
    QSize sizeHint() const override { return {640, 480}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return w * 3 / 4; }

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;  // 그래프를 큰 창으로 보기

private:
    QSvgRenderer m_renderer;
    QByteArray m_svg;
    bool m_empty = true;
};

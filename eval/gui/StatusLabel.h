// 색과 표시(✔ ⚠ ✖)로 상태를 보여 주는 글자 (정상 / 경고 / 오류 / 보통).
//
// [상속] QLabel을 상속한다. QLabel::show()와 이름이 같은 show(text, kind)는 인자가 달라 [함수 오버로딩]이다.
#pragma once
#include <QLabel>

class StatusLabel : public QLabel {
    Q_OBJECT
public:
    enum class Kind { Neutral, Ok, Warning, Error };
    explicit StatusLabel(QWidget* parent = nullptr);
    void show(const QString& text, Kind kind);
    // [가상 함수 재정의] 높이 = 지금 너비에서 줄바꿈했을 때의 높이.
    // Qt 기본 방식(너비에 따른 높이)을 쓰면 QFormLayout 안에서 카드가 세로로 크게 늘어나므로 직접 계산한다.
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void resizeEvent(QResizeEvent* event) override;  // 너비가 바뀌어 줄 수가 달라지면 레이아웃에 알린다

private:
    int m_lastHeight = 0;
};

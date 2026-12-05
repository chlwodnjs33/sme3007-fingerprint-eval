// 결과 화면 머리줄의 지표 타일: 작은 제목, 큰 값, 한 줄 설명.
//
// 값의 색(tone)은 스타일시트의 #tile[tone="..."] 규칙이 정한다 (코드에는 색이 없다).
//
// [상속] QFrame을 상속한다.
#pragma once
#include <QFrame>
#include <QLabel>

class MetricTile : public QFrame {
    Q_OBJECT
public:
    enum class Tone { Normal, Accent, Ok, Warning, Error };
    explicit MetricTile(const QString& caption, QWidget* parent = nullptr);
    void setValue(const QString& value, const QString& note = {}, Tone tone = Tone::Normal);
    void clear();

private:
    QLabel *m_caption, *m_value, *m_note;
};

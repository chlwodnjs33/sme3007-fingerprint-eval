// 지표 한 칸: [아이콘] 작은 제목 / 큰 값 / [상태 아이콘] 한 줄 설명.
// 결과 화면의 판정 요약 띠와 실행 화면의 오류 수 칸에 쓴다. 칸 사이는 세로 가는 선(스타일시트 #tile).
//
// 상태(통과 · 주의 · 오류)는 색과 아이콘을 함께 바꾼다: 색만으로 구분하지 않는다.
// 값의 색(tone)은 스타일시트의 #tile[tone="..."] 규칙이 정한다 (코드에는 색이 없다).
//
// [상속] QFrame을 상속한다.
#pragma once
#include <QFrame>
#include <QLabel>
#include <optional>

#include "Icons.h"

class MetricTile : public QFrame {
    Q_OBJECT
public:
    enum class Tone { Normal, Accent, Ok, Warning, Error, Dim };  // Dim: 0건처럼 눈에 띄지 않아도 되는 값
    explicit MetricTile(const QString& caption, QWidget* parent = nullptr);
    void setValue(const QString& value, const QString& note = {}, Tone tone = Tone::Normal);
    void setCaptionIcon(Icons::Kind kind);  // 제목 앞 아이콘 (실행 화면의 시간 초과 · 충돌 …)
    void setFirst(bool first);              // 줄의 첫 칸이면 왼쪽 선을 긋지 않는다
    void clear();

private:
    void refreshIcons();

    QLabel *m_captionIcon, *m_caption, *m_value, *m_noteIcon, *m_note;
    std::optional<Icons::Kind> m_captionKind;
    Tone m_tone = Tone::Normal;
};

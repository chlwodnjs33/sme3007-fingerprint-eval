// 아직 보여 줄 것이 없을 때의 안내 칸: 아이콘, 제목, 무엇을 하면 되는지 한 줄, 바로 가는 버튼.
// 빈 표나 "-"만 늘어놓는 대신, 다음에 할 일을 알려 준다 (예: 결과 화면 — "3 실행에서 평가를 시작하세요").
//
// [상속] QFrame을 상속한다.
#pragma once
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

class EmptyState : public QFrame {
    Q_OBJECT
public:
    EmptyState(const QString& title, const QString& text, QWidget* parent = nullptr);
    void setText(const QString& title, const QString& text);
    QPushButton* addButton(const QString& label, bool primary = false);  // 누르면 할 일은 부르는 쪽이 연결한다

private:
    QLabel *m_icon, *m_title, *m_text;
    QHBoxLayout* m_buttons;
};

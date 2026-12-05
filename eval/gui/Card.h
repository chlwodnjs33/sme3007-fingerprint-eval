// 제목이 있는 흰색 카드 (설정 묶음). 내용은 body()에 넣는다.
//
// [상속] QFrame을 상속해 제목 글자와 내용 영역을 한 번에 만든다. 모양은 스타일시트의 #card, #cardTitle.
#pragma once
#include <QFrame>
#include <QLabel>

class Card : public QFrame {
    Q_OBJECT
public:
    explicit Card(const QString& title, QWidget* parent = nullptr);
    QWidget* body() const { return m_body; }

private:
    QLabel* m_title;
    QWidget* m_body;
};

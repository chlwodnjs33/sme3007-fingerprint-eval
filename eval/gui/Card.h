// 문서 안의 구획 하나 (설정 묶음): 제목, 한 줄 설명, 내용. 상자 대신 아래쪽 가는 선으로 구획을 나눈다.
//
// 배치는 두 가지:
//   Side     제목과 설명을 왼쪽 열(176px)에, 내용을 오른쪽에 (성적서의 "항목 | 내용" 모양, 한 줄로 넓게 쓰는 화면)
//   Stacked  제목 아래에 내용 (화면을 좌우로 나눈 곳)
// 내용은 body()에 넣는다. 모양은 스타일시트의 #section, #sectionTitle, #sectionDesc.
//
// [상속] QFrame을 상속한다.
#pragma once
#include <QFrame>
#include <QLabel>

class FieldHint;

class Card : public QFrame {
    Q_OBJECT
public:
    enum class Layout { Stacked, Side };
    explicit Card(const QString& title, QWidget* parent = nullptr, Layout layout = Layout::Stacked);
    QWidget* body() const { return m_body; }
    void setDescription(const QString& text);  // 제목 아래 한 줄 설명: 이 구획에서 무엇을 정하는지
    void setLast(bool last);                    // 문서의 마지막 구획이면 아래 선을 긋지 않는다

private:
    QLabel* m_title;
    FieldHint* m_description;
    QWidget* m_body;
};

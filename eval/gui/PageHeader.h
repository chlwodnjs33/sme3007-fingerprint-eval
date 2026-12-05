// 문서(화면) 맨 위의 머리말: 몇 번째 단계인지, 제목, 이 단계에서 하는 일 한 줄, 화면 전용 버튼.
// 아래에 진한 선을 그어 성적서의 표제처럼 보이게 한다 (스타일시트 #pageHeader).
//
// [상속] QFrame을 상속한다.
#pragma once
#include <QFrame>
#include <QLabel>
#include <QList>

class PageHeader : public QFrame {
    Q_OBJECT
public:
    PageHeader(int step, int stepCount, const QString& title, const QString& description, const QList<QWidget*>& actions,
               QWidget* parent = nullptr);

private:
    QLabel* m_step;
    QLabel* m_title;
    QLabel* m_description;
};

// 각 단계 화면 맨 위의 머리말: 몇 번째 단계인지, 이 단계에서 무엇을 하는지, 다음 단계로 가는 버튼.
//
// 처음 쓰는 사람도 화면마다 "여기서 무엇을 하고, 끝나면 어디로 가는지" 알 수 있게 한다.
// 다음 단계로 갈 수 있는지(입력이 끝났는지)는 MainWindow가 setNextEnabled()로 알려 준다.
//
// [상속] QFrame을 상속한다. [시그널] 버튼을 누르면 nextRequested()를 보낸다.
#pragma once
#include <QFrame>
#include <QLabel>
#include <QPushButton>

class FieldHint;

class PageHeader : public QFrame {
    Q_OBJECT
public:
    // nextLabel이 비어 있으면 다음 단계 버튼을 만들지 않는다 (마지막 단계)
    PageHeader(int step, int stepCount, const QString& title, const QString& description, const QString& nextLabel,
               QWidget* parent = nullptr);
    void setNextEnabled(bool enabled, const QString& reason = {});  // reason: 못 넘어가는 이유 (버튼 풍선 도움말)

signals:
    void nextRequested();

private:
    QLabel* m_step;
    QLabel* m_title;
    FieldHint* m_description;
    QPushButton* m_next = nullptr;
};

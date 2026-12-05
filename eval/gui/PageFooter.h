// 문서(화면) 맨 아래: 왼쪽에 지금 상태 한 줄, 오른쪽에 이전 / (화면 전용 버튼) / 다음.
// 입력을 마친 시선이 닿는 아래쪽에 다음 단계 버튼을 둔다.
//
// [상속] QFrame을 상속한다. [시그널] 버튼을 누르면 prevRequested() / nextRequested()를 보낸다.
#pragma once
#include <QFrame>
#include <QLabel>
#include <QList>
#include <QPushButton>

class PageFooter : public QFrame {
    Q_OBJECT
public:
    // prevLabel / nextLabel이 비어 있으면 그 버튼을 만들지 않는다
    PageFooter(const QString& prevLabel, const QString& nextLabel, bool nextIsPrimary, const QList<QWidget*>& actions,
               QWidget* parent = nullptr);
    void setSummary(const QString& text) { m_summary->setText(text); }
    void setNextEnabled(bool enabled, const QString& reason = {});  // reason: 못 넘어가는 이유 (버튼 풍선 도움말)

signals:
    void prevRequested();
    void nextRequested();

private:
    QLabel* m_summary;
    QPushButton* m_prev = nullptr;
    QPushButton* m_next = nullptr;
};

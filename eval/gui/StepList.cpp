#include "StepList.h"

#include "StepDelegate.h"

StepList::StepList(QWidget* parent) : QListWidget(parent) {
    setObjectName("steps");
    setItemDelegate(new StepDelegate(this));  // [다형성] Qt는 기반 클래스 포인터로 우리 delegate의 paint()를 부른다
    setFrameShape(QFrame::NoFrame);
    setFocusPolicy(Qt::NoFocus);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
}

void StepList::addStep(const QString& title) {
    auto* item = new QListWidgetItem(title, this);
    item->setData(NumberRole, count());
    item->setData(StateRole, static_cast<int>(State::Pending));
}

void StepList::setStep(int index, State state, const QString& detail) {
    QListWidgetItem* it = item(index);
    if (!it) return;
    it->setData(DetailRole, detail);
    it->setData(StateRole, static_cast<int>(state));
    it->setToolTip(detail);
    // 잠긴 단계(평가 중의 설정·규칙)는 누를 수 없다
    it->setFlags(state == State::Locked ? it->flags() & ~Qt::ItemIsEnabled : it->flags() | Qt::ItemIsEnabled);
}

#include "PageFooter.h"

#include <QHBoxLayout>

#include "Icons.h"
#include "Theme.h"

PageFooter::PageFooter(const QString& prevLabel, const QString& nextLabel, bool nextIsPrimary, const QList<QWidget*>& actions,
                       QWidget* parent)
    : QFrame(parent), m_summary(new QLabel(this)) {
    setObjectName("pageFooter");
    m_summary->setObjectName("footerSummary");
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(Theme::space(Theme::Space::XXL), Theme::space(Theme::Space::M), Theme::space(Theme::Space::XXL),
                               Theme::space(Theme::Space::M));
    layout->setSpacing(Theme::space(Theme::Space::S));
    layout->addWidget(m_summary, 1);
    if (!prevLabel.isEmpty()) {
        m_prev = new QPushButton(Icons::make(Icons::Kind::Prev), prevLabel, this);
        connect(m_prev, &QPushButton::clicked, this, &PageFooter::prevRequested);
        layout->addWidget(m_prev);
    }
    for (QWidget* action : actions) {
        action->setParent(this);
        layout->addWidget(action);
    }
    if (!nextLabel.isEmpty()) {
        m_next = new QPushButton(nextLabel, this);
        if (nextIsPrimary) m_next->setObjectName("primary");
        m_next->setIcon(Icons::make(Icons::Kind::Next, Theme::color(nextIsPrimary ? Theme::Role::Card : Theme::Role::Text)));
        m_next->setLayoutDirection(Qt::RightToLeft);  // 화살표를 글자 오른쪽에
        connect(m_next, &QPushButton::clicked, this, &PageFooter::nextRequested);
        layout->addWidget(m_next);
    }
}

void PageFooter::setNextEnabled(bool enabled, const QString& reason) {
    if (!m_next) return;
    m_next->setEnabled(enabled);
    m_next->setToolTip(enabled ? QString() : reason);
}

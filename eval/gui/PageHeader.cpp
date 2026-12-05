#include "PageHeader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

#include "FieldHint.h"
#include "Icons.h"
#include "Theme.h"

PageHeader::PageHeader(int step, int stepCount, const QString& title, const QString& description, const QString& nextLabel,
                       QWidget* parent)
    : QFrame(parent),
      m_step(new QLabel(tr("%1 / %2단계").arg(step).arg(stepCount), this)),
      m_title(new QLabel(title, this)),
      m_description(new FieldHint(description, this)) {
    setObjectName("pageHeader");
    m_step->setObjectName("pageStep");
    m_title->setObjectName("pageTitle");
    m_description->setObjectName("pageDesc");

    auto* texts = new QVBoxLayout;
    texts->setSpacing(2);
    texts->addWidget(m_step);
    texts->addWidget(m_title);
    texts->addSpacing(2);
    texts->addWidget(m_description);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(2, 0, 2, 4);
    layout->setSpacing(24);
    layout->addLayout(texts, 1);
    if (!nextLabel.isEmpty()) {
        m_next = new QPushButton(nextLabel, this);
        m_next->setObjectName("primary");
        m_next->setIcon(Icons::make(Icons::Kind::Next, Theme::color(Theme::Role::Card)));
        m_next->setLayoutDirection(Qt::RightToLeft);  // 화살표 아이콘을 글자 오른쪽에
        connect(m_next, &QPushButton::clicked, this, &PageHeader::nextRequested);
        layout->addWidget(m_next, 0, Qt::AlignBottom);
    }
}

void PageHeader::setNextEnabled(bool enabled, const QString& reason) {
    if (!m_next) return;
    m_next->setEnabled(enabled);
    m_next->setToolTip(enabled ? QString() : reason);
}

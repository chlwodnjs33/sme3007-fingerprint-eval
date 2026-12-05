#include "PageHeader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

#include "Theme.h"

PageHeader::PageHeader(int step, int stepCount, const QString& title, const QString& description, const QList<QWidget*>& actions,
                       QWidget* parent)
    : QFrame(parent),
      m_step(new QLabel(tr("%1 / %2").arg(step).arg(stepCount), this)),
      m_title(new QLabel(title, this)),
      m_description(new QLabel(description, this)) {
    setObjectName("pageHeader");
    m_step->setObjectName("pageStep");
    m_title->setObjectName("pageTitle");
    m_description->setObjectName("pageDesc");
    m_description->setWordWrap(true);

    auto* texts = new QVBoxLayout;
    texts->setSpacing(Theme::space(Theme::Space::XS));
    texts->addWidget(m_step);
    texts->addWidget(m_title);
    texts->addWidget(m_description);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(Theme::space(Theme::Space::XXL), Theme::space(Theme::Space::XL), Theme::space(Theme::Space::XXL),
                               Theme::space(Theme::Space::L));
    layout->setSpacing(Theme::space(Theme::Space::S));
    layout->addLayout(texts, 1);
    for (QWidget* action : actions) {
        action->setParent(this);
        layout->addWidget(action, 0, Qt::AlignBottom);
    }
}

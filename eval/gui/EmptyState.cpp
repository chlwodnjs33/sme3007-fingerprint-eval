#include "EmptyState.h"

#include <QVBoxLayout>

#include "Icons.h"
#include "Theme.h"

EmptyState::EmptyState(const QString& title, const QString& text, QWidget* parent)
    : QFrame(parent), m_icon(new QLabel(this)), m_title(new QLabel(title, this)), m_text(new QLabel(text, this)), m_buttons(new QHBoxLayout) {
    setObjectName("emptyState");
    m_title->setObjectName("emptyTitle");
    m_text->setObjectName("emptyText");
    m_text->setWordWrap(true);
    m_text->setAlignment(Qt::AlignCenter);
    m_text->setFixedWidth(440);  // 줄바꿈한 높이를 레이아웃이 알 수 있게 폭을 정한다
    m_text->setMinimumHeight(m_text->heightForWidth(440));
    m_icon->setPixmap(Icons::pixmap(Icons::Kind::Info, Theme::color(Theme::Role::Muted), 32, devicePixelRatioF()));
    m_buttons->setSpacing(Theme::space(Theme::Space::S));

    auto* layout = new QVBoxLayout(this);
    const int pad = Theme::space(Theme::Space::XXL);
    layout->setContentsMargins(pad, pad, pad, pad);
    layout->setSpacing(Theme::space(Theme::Space::S));
    layout->addStretch(1);
    layout->addWidget(m_icon, 0, Qt::AlignHCenter);
    layout->addWidget(m_title, 0, Qt::AlignHCenter);
    layout->addWidget(m_text, 0, Qt::AlignHCenter);
    layout->addSpacing(Theme::space(Theme::Space::S));
    auto* row = new QHBoxLayout;
    row->addStretch(1);
    row->addLayout(m_buttons);
    row->addStretch(1);
    layout->addLayout(row);
    layout->addStretch(1);
}

void EmptyState::setText(const QString& title, const QString& text) {
    m_title->setText(title);
    m_text->setText(text);
}

QPushButton* EmptyState::addButton(const QString& label, bool primary) {
    auto* button = new QPushButton(label, this);
    if (primary) button->setObjectName("primary");
    m_buttons->addWidget(button);
    return button;
}

#include "Card.h"

#include <QHBoxLayout>
#include <QStyle>
#include <QVBoxLayout>

#include "FieldHint.h"
#include "Theme.h"

Card::Card(const QString& title, QWidget* parent, Layout layout)
    : QFrame(parent), m_title(new QLabel(title, this)), m_description(new FieldHint(QString(), this)), m_body(new QWidget(this)) {
    setObjectName("section");
    m_title->setObjectName("sectionTitle");
    m_description->setObjectName("sectionDesc");
    m_description->hide();  // 설명을 주면 보인다

    const int gap = Theme::space(Theme::Space::L);
    auto* heading = new QVBoxLayout;
    heading->setContentsMargins(0, 0, 0, 0);
    heading->setSpacing(Theme::space(Theme::Space::XS));
    heading->addWidget(m_title);
    heading->addWidget(m_description);
    if (layout == Layout::Side) {
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(0, gap, 0, gap);
        row->setSpacing(Theme::space(Theme::Space::XL));
        auto* headingBox = new QWidget(this);
        headingBox->setLayout(heading);
        headingBox->setFixedWidth(176);
        heading->addStretch(1);
        row->addWidget(headingBox);
        row->addWidget(m_body, 1);
    } else {
        auto* column = new QVBoxLayout(this);
        column->setContentsMargins(0, gap, 0, gap);
        column->setSpacing(Theme::space(Theme::Space::M));
        column->addLayout(heading);
        column->addWidget(m_body, 1);  // 옆 구획 높이에 맞춰 늘어나면 남는 공간은 본문 아래로
    }
}

void Card::setDescription(const QString& text) {
    m_description->setText(text);
    m_description->setVisible(!text.isEmpty());
}

void Card::setLast(bool last) {
    setProperty("last", last);
    style()->unpolish(this);
    style()->polish(this);
}

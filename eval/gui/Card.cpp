#include "Card.h"

#include <QVBoxLayout>

#include "FieldHint.h"

Card::Card(const QString& title, QWidget* parent) : QFrame(parent), m_title(new QLabel(title, this)), m_body(new QWidget(this)) {
    setObjectName("card");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 14);
    layout->setSpacing(8);
    m_title->setObjectName("cardTitle");
    layout->addWidget(m_title);
    layout->addWidget(m_body, 1);  // 카드가 옆 카드 높이에 맞춰 늘어나면 남는 공간은 본문 아래로 (제목은 위에 붙어 있게)
}

void Card::setDescription(const QString& text) {
    if (!m_description) {
        m_description = new FieldHint(text, this);
        m_description->setObjectName("cardDesc");
        static_cast<QVBoxLayout*>(layout())->insertWidget(1, m_description);  // 제목 바로 아래
    }
    m_description->setText(text);
}

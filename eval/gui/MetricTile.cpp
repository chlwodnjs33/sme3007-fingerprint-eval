#include "MetricTile.h"

#include <QStyle>
#include <QVBoxLayout>

MetricTile::MetricTile(const QString& caption, QWidget* parent)
    : QFrame(parent), m_caption(new QLabel(caption, this)), m_value(new QLabel("-", this)), m_note(new QLabel(this)) {
    setObjectName("tile");
    m_caption->setObjectName("tileCaption");
    m_value->setObjectName("tileValue");
    m_note->setObjectName("tileNote");
    m_note->setWordWrap(true);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 10, 14, 10);
    layout->setSpacing(2);
    layout->addWidget(m_caption);
    layout->addWidget(m_value);
    layout->addWidget(m_note);
    layout->addStretch(1);
}

void MetricTile::setValue(const QString& value, const QString& note, Tone tone) {
    static const char* names[] = {"normal", "accent", "ok", "warning", "error"};
    m_value->setText(value);
    m_note->setText(note);
    m_note->setToolTip(note);
    setProperty("tone", names[static_cast<int>(tone)]);
    // 속성이 바뀌면 스타일시트를 다시 적용해야 색이 바뀐다 (자식 글자들도)
    for (QWidget* w : std::initializer_list<QWidget*>{this, m_value, m_caption, m_note}) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
}

void MetricTile::clear() { setValue("-"); }

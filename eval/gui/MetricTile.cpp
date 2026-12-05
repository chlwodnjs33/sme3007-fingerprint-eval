#include "MetricTile.h"

#include <QHBoxLayout>
#include <QStyle>
#include <QVBoxLayout>

#include "Theme.h"

MetricTile::MetricTile(const QString& caption, QWidget* parent)
    : QFrame(parent),
      m_captionIcon(new QLabel(this)),
      m_caption(new QLabel(caption, this)),
      m_value(new QLabel("—", this)),
      m_noteIcon(new QLabel(this)),
      m_note(new QLabel(this)) {
    setObjectName("tile");
    m_caption->setObjectName("tileCaption");
    m_value->setObjectName("tileValue");
    m_note->setObjectName("tileNote");
    m_note->setWordWrap(true);
    m_captionIcon->hide();
    m_noteIcon->hide();

    const int s4 = Theme::space(Theme::Space::XS);
    auto* captionRow = new QHBoxLayout;
    captionRow->setSpacing(s4);
    captionRow->addWidget(m_captionIcon);
    captionRow->addWidget(m_caption, 1);
    auto* noteRow = new QHBoxLayout;
    noteRow->setSpacing(s4);
    noteRow->addWidget(m_noteIcon, 0, Qt::AlignTop);
    noteRow->addWidget(m_note, 1);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(Theme::space(Theme::Space::L), Theme::space(Theme::Space::M), Theme::space(Theme::Space::L),
                               Theme::space(Theme::Space::M));
    layout->setSpacing(s4);
    layout->addLayout(captionRow);
    layout->addWidget(m_value);
    layout->addLayout(noteRow);
    layout->addStretch(1);
}

void MetricTile::setCaptionIcon(Icons::Kind kind) {
    m_captionKind = kind;
    refreshIcons();
}

void MetricTile::setFirst(bool first) {
    setProperty("first", first);
    style()->unpolish(this);
    style()->polish(this);
}

void MetricTile::setValue(const QString& value, const QString& note, Tone tone) {
    static const char* names[] = {"normal", "accent", "ok", "warning", "error", "dim"};
    m_tone = tone;
    m_value->setText(value);
    m_note->setText(note);
    m_note->setToolTip(note);
    setProperty("tone", names[static_cast<int>(tone)]);
    // 속성이 바뀌면 스타일시트를 다시 적용해야 색이 바뀐다 (자식 글자들도)
    for (QWidget* w : std::initializer_list<QWidget*>{this, m_value, m_caption, m_note}) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
    refreshIcons();
}

void MetricTile::refreshIcons() {
    const qreal ratio = devicePixelRatioF();
    // 상태 아이콘: 통과 ✓, 주의 !, 오류 × (값과 같은 색)
    std::optional<Icons::Kind> noteKind;
    Theme::Role role = Theme::Role::Muted;
    if (m_tone == Tone::Ok) noteKind = Icons::Kind::Ok, role = Theme::Role::Ok;
    if (m_tone == Tone::Warning) noteKind = Icons::Kind::Mismatch, role = Theme::Role::Warning;
    if (m_tone == Tone::Error) noteKind = Icons::Kind::Crash, role = Theme::Role::Error;
    const int size = Theme::px(Theme::Size::Small) + 2;
    if (noteKind && !m_note->text().isEmpty()) m_noteIcon->setPixmap(Icons::pixmap(*noteKind, Theme::color(role), size, ratio));
    m_noteIcon->setVisible(noteKind && !m_note->text().isEmpty());
    if (m_captionKind) {
        const bool alert = m_tone == Tone::Warning || m_tone == Tone::Error;
        m_captionIcon->setPixmap(Icons::pixmap(*m_captionKind, Theme::color(alert ? role : Theme::Role::Muted), size, ratio));
    }
    m_captionIcon->setVisible(m_captionKind.has_value());
}

void MetricTile::clear() { setValue("—", {}, Tone::Dim); }

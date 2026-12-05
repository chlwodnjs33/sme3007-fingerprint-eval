#include "StatusLabel.h"

#include <algorithm>

#include "Theme.h"

StatusLabel::StatusLabel(QWidget* parent) : QLabel(parent) {
    setWordWrap(true);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    // 긴 경로가 창을 넓히지 않게 가로 크기는 레이아웃에 맡기고, 세로는 sizeHint()의 높이(줄바꿈한 높이)만큼 차지한다
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setMinimumWidth(1);
    setTextInteractionFlags(Qt::TextSelectableByMouse);
}

void StatusLabel::show(const QString& text, Kind kind) {
    const Theme::Role role = kind == Kind::Ok        ? Theme::Role::Ok
                             : kind == Kind::Warning ? Theme::Role::Warning
                             : kind == Kind::Error   ? Theme::Role::Error
                                                     : Theme::Role::Muted;
    const char* mark = kind == Kind::Ok ? "✔ " : kind == Kind::Warning ? "⚠ " : kind == Kind::Error ? "✖ " : "";
    setText(QString("<span style='color:%1'>%2%3</span>").arg(Theme::hex(role), mark, text.toHtmlEscaped()));
}

QSize StatusLabel::sizeHint() const {
    const int width = this->width() > 1 ? this->width() : 400;  // 아직 배치 전이면 적당한 너비로 계산
    return {1, std::max(heightForWidth(width), fontMetrics().height())};
}

void StatusLabel::resizeEvent(QResizeEvent* event) {
    QLabel::resizeEvent(event);
    const int height = sizeHint().height();
    if (height != m_lastHeight) {
        m_lastHeight = height;
        updateGeometry();
    }
}

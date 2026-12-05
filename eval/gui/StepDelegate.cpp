#include "StepDelegate.h"

#include <QPainter>

#include "Icons.h"
#include "StepList.h"
#include "Theme.h"

namespace {
constexpr int kHeight = 52;  // 한 칸 높이 (4의 배수)
constexpr int kMarkColumn = 28;
}  // namespace

QSize StepDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const { return {option.rect.width(), kHeight}; }

// 문서의 목차처럼 그린다:  번호(완료면 ✓)  단계 이름 / 한 줄 요약
//   지금 단계   흰 바탕 + 왼쪽 남색 막대, 이름은 남색 굵게
//   완료        초록 ✓
//   대기        회색 번호
//   잠김        흐린 글자 (평가 중의 설정 · 규칙)
void StepDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const auto state = static_cast<StepList::State>(index.data(StepList::StateRole).toInt());
    const bool current = option.state & QStyle::State_Selected;
    const bool hover = (option.state & QStyle::State_MouseOver) && !current && state != StepList::State::Locked;
    const QRect r = option.rect.adjusted(0, 0, 0, -Theme::space(Theme::Space::XS));  // 칸 사이 4px

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (current) {
        painter->fillRect(r, Theme::color(Theme::Role::Card));
        painter->fillRect(QRect(r.left(), r.top(), 3, r.height()), Theme::color(Theme::Role::Accent));
    } else if (hover) {
        painter->fillRect(r, Theme::color(Theme::Role::Field));
    }

    const QColor text = Theme::color(Theme::Role::Text), muted = Theme::color(Theme::Role::Muted), faint = Theme::color(Theme::Role::Faint);
    const QColor accent = Theme::color(Theme::Role::Accent);
    const bool locked = state == StepList::State::Locked;
    const bool done = state == StepList::State::Done && !current;

    // 번호 또는 ✓
    const QRect mark(r.left() + Theme::space(Theme::Space::M), r.top() + Theme::space(Theme::Space::S), kMarkColumn, 20);
    if (done) {
        const int size = 16;
        painter->drawPixmap(QPoint(mark.left(), mark.top() + 2),
                            Icons::pixmap(Icons::Kind::Check, Theme::color(Theme::Role::Ok), size, painter->device()->devicePixelRatioF()));
    } else {
        QFont numberFont = option.font;
        numberFont.setPixelSize(Theme::px(Theme::Size::Section));
        numberFont.setBold(true);
        painter->setFont(numberFont);
        painter->setPen(current ? accent : locked ? faint : muted);
        painter->drawText(mark, Qt::AlignLeft | Qt::AlignVCenter, QString::number(index.data(StepList::NumberRole).toInt()));
    }

    // 단계 이름과 한 줄 요약
    const int textLeft = mark.right() + Theme::space(Theme::Space::XS);
    const QRect textArea(textLeft, r.top() + Theme::space(Theme::Space::S), r.right() - textLeft - Theme::space(Theme::Space::S),
                         r.height() - Theme::space(Theme::Space::L));
    QFont titleFont = option.font;
    titleFont.setPixelSize(Theme::px(Theme::Size::Section));
    titleFont.setWeight(current ? QFont::Bold : QFont::DemiBold);
    painter->setFont(titleFont);
    painter->setPen(locked ? faint : current ? accent : text);
    painter->drawText(textArea, Qt::AlignLeft | Qt::AlignTop, index.data(Qt::DisplayRole).toString());
    QFont detailFont = option.font;
    detailFont.setPixelSize(Theme::px(Theme::Size::Small));
    painter->setFont(detailFont);
    painter->setPen(locked ? faint : muted);
    const QString detail = QFontMetrics(detailFont).elidedText(index.data(StepList::DetailRole).toString(), Qt::ElideRight, textArea.width());
    painter->drawText(textArea, Qt::AlignLeft | Qt::AlignBottom, detail);
    painter->restore();
}

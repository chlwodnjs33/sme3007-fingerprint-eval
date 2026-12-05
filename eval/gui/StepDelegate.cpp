#include "StepDelegate.h"

#include <QPainter>
#include <QPainterPath>

#include "StepList.h"
#include "Theme.h"

namespace {
constexpr int kHeight = 58;
constexpr int kCircle = 24;
}  // namespace

QSize StepDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const { return {option.rect.width(), kHeight}; }

void StepDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const auto state = static_cast<StepList::State>(index.data(StepList::StateRole).toInt());
    const bool current = option.state & QStyle::State_Selected;
    const bool hover = (option.state & QStyle::State_MouseOver) && !current && state != StepList::State::Locked;
    const QRect r = option.rect;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    // 바탕: 지금 단계는 밝은 바탕 + 왼쪽 강조 막대
    if (current || hover) painter->fillRect(r, Theme::color(Theme::Role::InkRaised));
    if (current) painter->fillRect(QRect(r.left(), r.top(), 3, r.height()), Theme::color(Theme::Role::Accent).lighter(150));

    // 번호 원: 완료 = 초록 원 + ✓, 지금 단계 = 강조색 원 + 번호, 대기 = 테두리만, 잠김 = 흐린 테두리
    const QRectF circle(r.left() + 18, r.top() + (kHeight - kCircle) / 2.0, kCircle, kCircle);
    const QColor muted = Theme::color(Theme::Role::InkMuted);
    QColor fill = Qt::transparent, edge = muted, mark = Theme::color(Theme::Role::InkText);
    if (state == StepList::State::Done) fill = edge = Theme::color(Theme::Role::Ok), mark = Qt::white;
    if (current) fill = edge = Theme::color(Theme::Role::Accent).lighter(130), mark = Qt::white;
    if (state == StepList::State::Locked) edge = mark = muted.darker(130);
    painter->setPen(QPen(edge, 1.5));
    painter->setBrush(fill);
    painter->drawEllipse(circle);
    if (state == StepList::State::Done && !current) {
        QPainterPath check;
        check.moveTo(circle.left() + 7, circle.center().y() + 0.5);
        check.lineTo(circle.left() + 10.5, circle.center().y() + 4);
        check.lineTo(circle.right() - 6.5, circle.top() + 8);
        painter->setPen(QPen(mark, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(check);
    } else {
        QFont numberFont = option.font;
        numberFont.setBold(true);
        painter->setFont(numberFont);
        painter->setPen(mark);
        painter->drawText(circle, Qt::AlignCenter, QString::number(index.data(StepList::NumberRole).toInt()));
    }

    // 단계 이름과 한 줄 요약
    const int textLeft = static_cast<int>(circle.right()) + 12;
    const QRect textArea(textLeft, r.top() + 9, r.right() - textLeft - 10, kHeight - 18);
    QFont titleFont = option.font;
    titleFont.setPointSizeF(option.font.pointSizeF() + 1.5);
    titleFont.setBold(current);
    painter->setFont(titleFont);
    painter->setPen(state == StepList::State::Locked ? muted.darker(130) : current ? QColor(Qt::white) : Theme::color(Theme::Role::InkText));
    painter->drawText(textArea, Qt::AlignLeft | Qt::AlignTop, index.data(Qt::DisplayRole).toString());
    QFont detailFont = option.font;
    detailFont.setPointSizeF(option.font.pointSizeF() - 0.5);
    painter->setFont(detailFont);
    painter->setPen(muted);
    const QString detail = QFontMetrics(detailFont).elidedText(index.data(StepList::DetailRole).toString(), Qt::ElideRight, textArea.width());
    painter->drawText(textArea, Qt::AlignLeft | Qt::AlignBottom, detail);
    painter->restore();
}

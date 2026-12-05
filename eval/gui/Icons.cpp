#include "Icons.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include "Theme.h"

namespace {
// 24 × 24 칸에 아이콘 하나를 그린다
void draw(QPainter& p, Icons::Kind kind, const QColor& color) {
    QPen pen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    switch (kind) {
        case Icons::Kind::Play: {
            QPainterPath path;
            path.moveTo(8, 5);
            path.lineTo(19, 12);
            path.lineTo(8, 19);
            path.closeSubpath();
            p.setBrush(color);
            p.drawPath(path);
            break;
        }
        case Icons::Kind::Stop:
            p.setBrush(color);
            p.drawRoundedRect(QRectF(6, 6, 12, 12), 2, 2);
            break;
        case Icons::Kind::Folder: {
            QPainterPath path;
            path.moveTo(3, 7);
            path.lineTo(9, 7);
            path.lineTo(11, 9);
            path.lineTo(21, 9);
            path.lineTo(21, 19);
            path.lineTo(3, 19);
            path.closeSubpath();
            p.drawPath(path);
            break;
        }
        case Icons::Kind::Check:
            p.drawPolyline(QPolygonF({QPointF(5, 12.5), QPointF(10, 17), QPointF(19, 7)}));
            break;
        case Icons::Kind::Retry: {
            p.drawArc(QRectF(5, 5, 14, 14), 60 * 16, 280 * 16);
            QPainterPath head;  // 화살촉
            head.moveTo(16, 3.5);
            head.lineTo(17.5, 7.5);
            head.lineTo(13.5, 8.5);
            p.drawPath(head);
            break;
        }
        case Icons::Kind::Save:
            p.drawRoundedRect(QRectF(4, 4, 16, 16), 2, 2);
            p.drawRect(QRectF(8, 4, 8, 5));
            p.drawRect(QRectF(7, 13, 10, 7));
            break;
        case Icons::Kind::Load:
            p.drawLine(QPointF(12, 4), QPointF(12, 15));
            p.drawPolyline(QPolygonF({QPointF(7.5, 10.5), QPointF(12, 15), QPointF(16.5, 10.5)}));
            p.drawPolyline(QPolygonF({QPointF(4, 15), QPointF(4, 20), QPointF(20, 20), QPointF(20, 15)}));
            break;
        case Icons::Kind::Document: {
            QPainterPath path;
            path.moveTo(6, 3);
            path.lineTo(14, 3);
            path.lineTo(19, 8);
            path.lineTo(19, 21);
            path.lineTo(6, 21);
            path.closeSubpath();
            p.drawPath(path);
            p.drawLine(QPointF(9, 12), QPointF(16, 12));
            p.drawLine(QPointF(9, 16), QPointF(16, 16));
            break;
        }
        case Icons::Kind::Next:  // 다음 단계 (오른쪽 화살표)
            p.drawLine(QPointF(5, 12), QPointF(19, 12));
            p.drawPolyline(QPolygonF({QPointF(13, 6), QPointF(19, 12), QPointF(13, 18)}));
            break;
    }
}
}  // namespace

QIcon Icons::make(Kind kind, const QColor& color) {
    const QColor ink = color.isValid() ? color : Theme::color(Theme::Role::Text);
    QIcon icon;
    for (int size : {16, 24, 32, 48}) {  // 화면 배율마다 알맞은 크기를 Qt가 고른다
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(size / 24.0, size / 24.0);
        draw(painter, kind, ink);
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

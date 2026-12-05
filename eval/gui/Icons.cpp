#include "Icons.h"

#include <QPainter>
#include <QSvgRenderer>

#include "Theme.h"

namespace {
const char* fileName(Icons::Kind kind) {
    switch (kind) {
        case Icons::Kind::Play: return "play";
        case Icons::Kind::Stop: return "stop";
        case Icons::Kind::Folder: return "folder";
        case Icons::Kind::Check: return "check";
        case Icons::Kind::Retry: return "retry";
        case Icons::Kind::Save: return "save";
        case Icons::Kind::Load: return "load";
        case Icons::Kind::Document: return "document";
        case Icons::Kind::Next: return "next";
        case Icons::Kind::Prev: return "prev";
        case Icons::Kind::Ok: return "ok";
        case Icons::Kind::Fail: return "fail";
        case Icons::Kind::Timeout: return "timeout";
        case Icons::Kind::Crash: return "crash";
        case Icons::Kind::Mismatch: return "mismatch";
        case Icons::Kind::Process: return "process";
        case Icons::Kind::Info: return "info";
    }
    return "info";
}
}  // namespace

QPixmap Icons::pixmap(Kind kind, const QColor& color, int logicalSize, qreal devicePixelRatio) {
    const int size = qRound(logicalSize * devicePixelRatio);
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QSvgRenderer renderer(QString(":/icons/%1.svg").arg(fileName(kind)));
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.render(&painter, QRectF(0, 0, size, size));
    // 검은 선을 원하는 색으로: 그림이 있는 곳(불투명한 곳)만 색으로 덮는다
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(pixmap.rect(), color.isValid() ? color : Theme::color(Theme::Role::Text));
    painter.end();
    pixmap.setDevicePixelRatio(devicePixelRatio);
    return pixmap;
}

QIcon Icons::make(Kind kind, const QColor& color) {
    QIcon icon;
    for (int size : {16, 24, 32, 48}) icon.addPixmap(pixmap(kind, color, size));  // 화면 배율마다 알맞은 크기를 Qt가 고른다
    return icon;
}

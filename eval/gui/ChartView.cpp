#include "ChartView.h"

#include <QDialog>
#include <QPainter>
#include <QVBoxLayout>

ChartView::ChartView(QWidget* parent) : QWidget(parent) {
    setMinimumSize(320, 240);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    setToolTip(tr("두 번 클릭하면 크게 봅니다"));
}

void ChartView::setSvg(const QByteArray& svg) {
    m_svg = svg;
    m_empty = !m_renderer.load(svg);
    update();
}

void ChartView::clear() {
    m_svg.clear();
    m_empty = true;
    update();
}

void ChartView::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), Qt::white);
    if (m_empty) {
        painter.setPen(palette().color(QPalette::PlaceholderText));
        painter.drawText(rect(), Qt::AlignCenter, tr("평가를 실행하면 그래프가 표시됩니다."));
        return;
    }
    QSizeF size = m_renderer.defaultSize();
    size.scale(this->size(), Qt::KeepAspectRatio);
    const QRectF area(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size);
    m_renderer.render(&painter, area);
}

void ChartView::mouseDoubleClickEvent(QMouseEvent*) {
    if (m_empty) return;
    QDialog dialog(window());
    dialog.setWindowTitle(tr("그래프"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* big = new ChartView(&dialog);  // 같은 클래스로 큰 창에 다시 그린다
    big->setSvg(m_svg);
    big->setToolTip(QString());
    layout->addWidget(big);
    dialog.resize(1100, 825);
    dialog.exec();
}

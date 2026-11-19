#include "Widgets.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QPainter>
#include <QVBoxLayout>

// ------------------------------------------------------------------ PathEdit
PathEdit::PathEdit(Mode mode, const QString& filter, QWidget* parent)
    : QWidget(parent), m_mode(mode), m_filter(filter), m_edit(new QLineEdit(this)), m_button(new QToolButton(this)) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    m_button->setText(tr("찾아보기…"));
    m_button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    layout->addWidget(m_edit, 1);
    layout->addWidget(m_button);
    connect(m_button, &QToolButton::clicked, this, &PathEdit::browse);
    connect(m_edit, &QLineEdit::editingFinished, this, [this] { emit pathChanged(m_edit->text()); });
}

void PathEdit::setPath(const QString& path) {
    if (m_edit->text() != path) m_edit->setText(path);
}

void PathEdit::browse() {
    QString path;
    switch (m_mode) {
        case Mode::OpenFile: path = QFileDialog::getOpenFileName(this, tr("파일 선택"), m_edit->text(), m_filter); break;
        case Mode::SaveFile: path = QFileDialog::getSaveFileName(this, tr("저장할 파일"), m_edit->text(), m_filter); break;
        case Mode::Folder: path = QFileDialog::getExistingDirectory(this, tr("폴더 선택"), m_edit->text()); break;
    }
    if (path.isEmpty()) return;  // 취소
    path = QDir::toNativeSeparators(path);
    m_edit->setText(path);
    emit pathChanged(path);
}

// ------------------------------------------------------------------ ChartView
ChartView::ChartView(QWidget* parent) : QWidget(parent) {
    setMinimumSize(320, 240);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

void ChartView::setSvg(const QByteArray& svg) {
    m_empty = !m_renderer.load(svg);
    update();
}

void ChartView::clear() {
    m_empty = true;
    update();
}

void ChartView::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), palette().window());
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

// ------------------------------------------------------------------ Card
Card::Card(const QString& title, QWidget* parent) : QFrame(parent), m_body(new QWidget(this)) {
    setObjectName("card");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 14);
    layout->setSpacing(8);
    auto* label = new QLabel(title, this);
    label->setObjectName("cardTitle");
    layout->addWidget(label);
    layout->addWidget(m_body);
}

// ------------------------------------------------------------------ StatusLabel
StatusLabel::StatusLabel(QWidget* parent) : QLabel(parent) {
    setWordWrap(true);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);  // 긴 경로가 창을 넓히지 않게
    setMinimumWidth(1);
    setTextInteractionFlags(Qt::TextSelectableByMouse);
}

void StatusLabel::show(const QString& text, Kind kind) {
    const char* color = kind == Kind::Ok ? "#18794e" : kind == Kind::Warning ? "#b25e09" : kind == Kind::Error ? "#c4320a" : "#5d6675";
    const char* mark = kind == Kind::Ok ? "✔ " : kind == Kind::Warning ? "⚠ " : kind == Kind::Error ? "✖ " : "";
    setText(QString("<span style='color:%1'>%2%3</span>").arg(color, mark, text.toHtmlEscaped()));
}

QString formatDuration(double seconds) {
    if (seconds < 0) return "-";
    const int t = static_cast<int>(seconds + 0.5);
    if (t < 60) return QString("%1초").arg(t);
    if (t < 3600) return QString("%1분 %2초").arg(t / 60).arg(t % 60);
    return QString("%1시간 %2분").arg(t / 3600).arg((t % 3600) / 60);
}

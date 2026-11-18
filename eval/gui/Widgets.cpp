#include "Widgets.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QPainter>
#include <QVBoxLayout>

PathEdit::PathEdit(Mode mode, const QString& filter, QWidget* parent)
    : QWidget(parent), mode_(mode), filter_(filter), edit_(new QLineEdit(this)), button_(new QToolButton(this)) {
    auto* l = new QHBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(6);
    button_->setText(tr("찾아보기…"));
    button_->setToolButtonStyle(Qt::ToolButtonTextOnly);
    l->addWidget(edit_, 1);
    l->addWidget(button_);
    connect(button_, &QToolButton::clicked, this, &PathEdit::browse);
    connect(edit_, &QLineEdit::editingFinished, this, [this] { emit pathChanged(edit_->text()); });
}

void PathEdit::setPath(const QString& p) {
    if (edit_->text() != p) edit_->setText(p);
}

void PathEdit::browse() {
    QString p;
    switch (mode_) {
        case Mode::OpenFile: p = QFileDialog::getOpenFileName(this, tr("파일 선택"), edit_->text(), filter_); break;
        case Mode::SaveFile: p = QFileDialog::getSaveFileName(this, tr("저장할 파일"), edit_->text(), filter_); break;
        case Mode::Folder: p = QFileDialog::getExistingDirectory(this, tr("폴더 선택"), edit_->text()); break;
    }
    if (p.isEmpty()) return;
    p = QDir::toNativeSeparators(p);
    edit_->setText(p);
    emit pathChanged(p);
}

ChartView::ChartView(QWidget* parent) : QWidget(parent) {
    setMinimumSize(320, 240);
    QSizePolicy sp(QSizePolicy::Expanding, QSizePolicy::Expanding);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
}

void ChartView::setSvg(const QByteArray& svg) {
    empty_ = !renderer_.load(svg);
    update();
}

void ChartView::clear() {
    empty_ = true;
    update();
}

void ChartView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().window());
    if (empty_) {
        p.setPen(palette().color(QPalette::PlaceholderText));
        p.drawText(rect(), Qt::AlignCenter, tr("평가를 실행하면 그래프가 표시됩니다."));
        return;
    }
    QSizeF s = renderer_.defaultSize();
    s.scale(size(), Qt::KeepAspectRatio);
    QRectF r(QPointF((width() - s.width()) / 2, (height() - s.height()) / 2), s);
    renderer_.render(&p, r);
}

Card::Card(const QString& title, QWidget* parent) : QFrame(parent), body_(new QWidget(this)) {
    setObjectName("card");
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(16, 12, 16, 14);
    l->setSpacing(8);
    auto* t = new QLabel(title, this);
    t->setObjectName("cardTitle");
    l->addWidget(t);
    l->addWidget(body_);
}

StatusLabel::StatusLabel(QWidget* parent) : QLabel(parent) {
    setWordWrap(true);
    // long unbreakable paths must not widen the window
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    setMinimumWidth(1);
    setTextInteractionFlags(Qt::TextSelectableByMouse);
}

void StatusLabel::show(const QString& text, Kind kind) {
    const char* color = kind == Kind::Ok ? "#18794e" : kind == Kind::Warning ? "#b25e09" : kind == Kind::Error ? "#c4320a" : "#5d6675";
    const char* mark = kind == Kind::Ok ? "✔ " : kind == Kind::Warning ? "⚠ " : kind == Kind::Error ? "✖ " : "";
    setText(QString("<span style='color:%1'>%2%3</span>").arg(color, mark, text.toHtmlEscaped()));
}

QString formatDuration(double s) {
    if (s < 0) return "-";
    const int t = static_cast<int>(s + 0.5);
    if (t < 60) return QString("%1초").arg(t);
    if (t < 3600) return QString("%1분 %2초").arg(t / 60).arg(t % 60);
    return QString("%1시간 %2분").arg(t / 3600).arg((t % 3600) / 60);
}

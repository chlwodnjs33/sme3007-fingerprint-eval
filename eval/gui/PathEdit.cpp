#include "PathEdit.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>

#include "Icons.h"

PathEdit::PathEdit(Mode mode, const QString& filter, QWidget* parent)
    : QWidget(parent), m_mode(mode), m_filter(filter), m_edit(new QLineEdit(this)), m_button(new QToolButton(this)) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    m_button->setText(tr("찾아보기…"));
    m_button->setIcon(Icons::make(mode == Mode::Folder ? Icons::Kind::Folder : Icons::Kind::Document));
    m_button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    layout->addWidget(m_edit, 1);
    layout->addWidget(m_button);
    connect(m_button, &QToolButton::clicked, this, &PathEdit::browse);
    connect(m_edit, &QLineEdit::editingFinished, this, [this] { emit pathChanged(m_edit->text()); });
}

void PathEdit::setPath(const QString& path) {
    const QString native = QDir::toNativeSeparators(path);  // C:/a/b 와 C:\a\b 가 섞여 보이지 않게
    if (m_edit->text() != native) m_edit->setText(native);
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

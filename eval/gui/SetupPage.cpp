#include "SetupPage.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QPixmap>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>

SetupPage::SetupPage(AppState* state, QWidget* parent) : QWidget(parent), st_(state) {
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* left = new QVBoxLayout;
    left->setSpacing(14);

    // ---- algorithm
    auto* alg = new Card(tr("평가 대상 알고리즘 (DLL)"), this);
    auto* af = new QFormLayout(alg->body());
    af->setContentsMargins(0, 0, 0, 0);
    dll_ = new PathEdit(PathEdit::Mode::OpenFile, tr("지문인식 DLL (*.dll)"), this);
    dll_->setPlaceholder(tr("KISA_Enroll / KISA_Attempt / KISA_Compare 를 제공하는 DLL"));
    dllInfo_ = new StatusLabel(this);
    af->addRow(tr("DLL 파일"), dll_);
    af->addRow(QString(), dllInfo_);
    left->addWidget(alg);

    // ---- database
    auto* dbc = new Card(tr("테스트 지문 DB"), this);
    auto* df = new QFormLayout(dbc->body());
    df->setContentsMargins(0, 0, 0, 0);
    db_ = new PathEdit(PathEdit::Mode::Folder, {}, this);
    db_->setPlaceholder(tr("지문 영상 폴더 (TIFF / BMP / PGM / RAW)"));
    scheme_ = new QComboBox(this);
    scheme_->addItem(tr("자동 판별"), static_cast<int>(fpe::NamingScheme::Auto));
    scheme_->addItem(tr("<손가락>_<순번>.확장자  (FVC: 101_1.tif)"), static_cast<int>(fpe::NamingScheme::SubjectUnderscore));
    scheme_->addItem(tr("손가락별 하위 폴더"), static_cast<int>(fpe::NamingScheme::FolderPerSubject));
    itype_ = new QComboBox(this);
    for (const auto& sp : fpe::sensorProfiles())
        itype_->addItem(QString("%1 - %2  (%3 × %4)  %5").arg(sp.iType).arg(sp.name).arg(sp.width).arg(sp.height).arg(sp.description),
                        sp.iType);
    dbInfo_ = new StatusLabel(this);
    df->addRow(tr("DB 폴더"), db_);
    df->addRow(tr("파일명 규칙"), scheme_);
    df->addRow(tr("센서 종류 (iType)"), itype_);
    df->addRow(QString(), dbInfo_);
    left->addWidget(dbc);

    // ---- folders
    auto* fc = new Card(tr("저장 폴더"), this);
    auto* ff = new QFormLayout(fc->body());
    ff->setContentsMargins(0, 0, 0, 0);
    templates_ = new PathEdit(PathEdit::Mode::Folder, {}, this);
    output_ = new PathEdit(PathEdit::Mode::Folder, {}, this);
    reports_ = new PathEdit(PathEdit::Mode::Folder, {}, this);
    reports_->setPlaceholder(tr("비워 두면 평가 결과 폴더 안의 report 폴더"));
    ff->addRow(tr("알고리즘 생성물 (템플릿)"), templates_);
    ff->addRow(tr("평가 로그 (로그·계획·설정)"), output_);
    ff->addRow(tr("결과 리포트"), reports_);
    auto* note = new QLabel(tr("실행할 때마다 run_<날짜_시각> 폴더가 새로 만들어지므로 이전 결과를 덮어쓰지 않습니다."), this);
    note->setObjectName("hint");
    note->setWordWrap(true);
    ff->addRow(QString(), note);
    left->addWidget(fc);
    left->addStretch(1);
    outer->addLayout(left, 3);

    // ---- preview
    auto* pc = new Card(tr("영상 미리보기"), this);
    auto* pl = new QVBoxLayout(pc->body());
    pl->setContentsMargins(0, 0, 0, 0);
    preview_ = new QLabel(this);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumSize(260, 280);
    preview_->setObjectName("preview");
    previewInfo_ = new QLabel(this);
    previewInfo_->setObjectName("hint");
    previewInfo_->setWordWrap(true);
    pl->addWidget(preview_, 1);
    pl->addWidget(previewInfo_);
    outer->addWidget(pc, 2);

    connect(dll_, &PathEdit::pathChanged, this, [this](const QString& p) { st_->setDll(p); });
    connect(db_, &PathEdit::pathChanged, this, [this](const QString& p) {
        st_->setDatabase(p, static_cast<fpe::NamingScheme>(scheme_->currentData().toInt()));
    });
    connect(scheme_, &QComboBox::currentIndexChanged, this, [this] {
        if (!st_->dbPath.isEmpty()) st_->setDatabase(st_->dbPath, static_cast<fpe::NamingScheme>(scheme_->currentData().toInt()));
    });
    connect(itype_, &QComboBox::currentIndexChanged, this, [this] { st_->setIType(itype_->currentData().toInt()); });
    connect(templates_, &PathEdit::pathChanged, this, [this](const QString& p) { st_->templateDir = p; });
    connect(output_, &PathEdit::pathChanged, this, [this](const QString& p) { st_->outputDir = p; });
    connect(reports_, &PathEdit::pathChanged, this, [this](const QString& p) { st_->reportDir = p; });
    connect(st_, &AppState::setupChanged, this, &SetupPage::refresh);
    refresh();
}

void SetupPage::refresh() {
    QSignalBlocker b1(scheme_), b2(itype_);
    dll_->setPath(st_->dllPath);
    db_->setPath(st_->dbPath);
    templates_->setPath(st_->templateDir);
    output_->setPath(st_->outputDir);
    reports_->setPath(st_->reportDir);
    scheme_->setCurrentIndex(scheme_->findData(static_cast<int>(st_->scheme)));
    itype_->setCurrentIndex(itype_->findData(st_->iType));
    if (st_->dllPath.isEmpty()) dllInfo_->show(tr("DLL을 선택하세요."), StatusLabel::Kind::Neutral);
    else dllInfo_->show(st_->dllInfo, st_->dllOk ? StatusLabel::Kind::Ok : StatusLabel::Kind::Error);
    if (st_->dbPath.isEmpty()) dbInfo_->show(tr("지문 영상 폴더를 선택하세요."), StatusLabel::Kind::Neutral);
    else dbInfo_->show(st_->dbInfo, st_->db ? StatusLabel::Kind::Ok : StatusLabel::Kind::Error);
    updatePreview();
}

void SetupPage::updatePreview() {
    if (!st_->db) {
        preview_->setPixmap({});
        preview_->setText(tr("DB를 선택하면 첫 영상이 표시됩니다."));
        previewInfo_->clear();
        return;
    }
    const auto& s = st_->db->samples().front();
    fpe::GrayImage img;
    std::string err;
    const fpe::SensorProfile* sp = fpe::findSensor(st_->iType);
    if (!fpe::loadImage(s.path, img, &err, sp ? sp->width : 0, sp ? sp->height : 0)) {
        preview_->setPixmap({});
        preview_->setText(qs(err));
        return;
    }
    QImage q(img.pixels.data(), img.width, img.height, img.width, QImage::Format_Grayscale8);
    preview_->setPixmap(QPixmap::fromImage(q.copy()).scaled(preview_->size() - QSize(8, 8), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    QString info = tr("%1 · %2 × %3").arg(qs(s.id)).arg(img.width).arg(img.height);
    if (sp && (sp->width != img.width || sp->height != img.height))
        info += tr("  ⚠ iType %1 의 크기(%2 × %3)와 다릅니다").arg(sp->iType).arg(sp->width).arg(sp->height);
    previewInfo_->setText(info);
}

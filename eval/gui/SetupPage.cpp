#include "SetupPage.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QPixmap>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "Card.h"
#include "FieldHint.h"
#include "eval/Errors.h"
#include "eval/Image.h"

SetupPage::SetupPage(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(14);  // 카드 사이 간격을 다른 화면과 같게
    auto* left = new QVBoxLayout;
    left->setSpacing(14);

    // ---- 알고리즘
    auto* algorithmCard = new Card(tr("평가 대상 알고리즘 (DLL)"), this);
    algorithmCard->setDescription(tr("K-NBTC 규격 함수 3개(KISA_Enroll · KISA_Attempt · KISA_Compare)가 들어 있는 지문인식 DLL. "
                                     "32비트 · 64비트 모두 평가할 수 있습니다."));
    auto* algorithmForm = new QFormLayout(algorithmCard->body());
    algorithmForm->setContentsMargins(0, 0, 0, 0);
    m_dll = new PathEdit(PathEdit::Mode::OpenFile, tr("지문인식 DLL (*.dll)"), this);
    m_dll->setPlaceholder(tr("KISA_Enroll · KISA_Attempt · KISA_Compare 함수가 있는 DLL"));
    m_dllInfo = new StatusLabel(this);
    algorithmForm->addRow(tr("DLL 파일"), m_dll);
    algorithmForm->addRow(QString(), m_dllInfo);
    left->addWidget(algorithmCard);

    // ---- 테스트 DB
    auto* databaseCard = new Card(tr("테스트 지문 DB"), this);
    databaseCard->setDescription(tr("손가락마다 여러 장씩 찍은 지문 영상 폴더. 예: FVC2002_DB3_B (손가락 10개 × 8장, 80장)"));
    auto* databaseForm = new QFormLayout(databaseCard->body());
    databaseForm->setContentsMargins(0, 0, 0, 0);
    m_database = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_database->setPlaceholder(tr("지문 영상 폴더 (TIFF / BMP / PGM / RAW)"));
    m_scheme = new QComboBox(this);
    m_scheme->addItem(tr("자동 판별"), static_cast<int>(fpe::NamingScheme::Auto));
    m_scheme->addItem(tr("<손가락>_<순번>.확장자  (FVC: 101_1.tif)"), static_cast<int>(fpe::NamingScheme::SubjectUnderscore));
    m_scheme->addItem(tr("손가락별 하위 폴더"), static_cast<int>(fpe::NamingScheme::FolderPerSubject));
    m_iType = new QComboBox(this);
    for (const fpe::SensorProfile& sensor : fpe::SensorProfile::all())
        m_iType->addItem(tr("%1: %2 (%3 × %4) — %5")
                             .arg(sensor.iType)
                             .arg(QString::fromUtf8(sensor.name))
                             .arg(sensor.width)
                             .arg(sensor.height)
                             .arg(uiText(sensor.description)),  // 센서 설명은 영어 원문 → 한국어
                         sensor.iType);
    m_databaseInfo = new StatusLabel(this);
    databaseForm->addRow(tr("DB 폴더"), m_database);
    databaseForm->addRow(tr("파일명 규칙"), m_scheme);
    databaseForm->addRow(QString(), new FieldHint(tr("파일 이름이나 폴더로 어느 영상이 같은 손가락인지 알아냅니다. 보통은 자동 판별이면 됩니다."), this));
    databaseForm->addRow(tr("센서 종류 (iType)"), m_iType);
    databaseForm->addRow(QString(), new FieldHint(tr("알고리즘에 알려 주는 센서 종류. DB를 고르면 영상 크기를 보고 자동으로 맞춥니다."), this));
    databaseForm->addRow(QString(), m_databaseInfo);
    left->addWidget(databaseCard);

    // ---- 저장 폴더
    auto* folderCard = new Card(tr("저장 폴더"), this);
    folderCard->setDescription(tr("평가가 만드는 파일이 저장되는 곳. 기본 위치가 정해져 있으니 바꾸지 않아도 됩니다."));
    auto* folderForm = new QFormLayout(folderCard->body());
    folderForm->setContentsMargins(0, 0, 0, 0);
    m_templates = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_output = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_reports = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_reports->setPlaceholder(tr("비워 두면 평가 결과 폴더 안의 report 폴더"));
    folderForm->addRow(tr("알고리즘 생성물 (템플릿)"), m_templates);
    folderForm->addRow(QString(), new FieldHint(tr("알고리즘이 지문에서 뽑아낸 특징 데이터(템플릿) 파일"), this));
    folderForm->addRow(tr("평가 로그 (로그·계획·설정)"), m_output);
    folderForm->addRow(QString(), new FieldHint(tr("함수 호출 기록, 시험 계획, 설정, 지표가 평가마다 run_<날짜_시각> 폴더로 저장됩니다"), this));
    folderForm->addRow(tr("결과 리포트"), m_reports);
    auto* note = new QLabel(tr("실행할 때마다 run_<날짜_시각> 폴더가 새로 만들어지므로 이전 결과를 덮어쓰지 않습니다."), this);
    note->setObjectName("hint");
    note->setWordWrap(true);
    folderForm->addRow(QString(), note);
    left->addWidget(folderCard);
    left->addStretch(1);
    outer->addLayout(left, 3);

    // ---- 영상 미리보기
    auto* previewCard = new Card(tr("영상 미리보기"), this);
    previewCard->setDescription(tr("DB의 첫 영상입니다. 지문이 제대로 보이지 않으면 센서 종류(iType)를 확인하세요."));
    auto* previewLayout = new QVBoxLayout(previewCard->body());
    previewLayout->setContentsMargins(0, 0, 0, 0);
    m_preview = new QLabel(this);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setMinimumSize(260, 280);
    m_preview->setObjectName("preview");
    m_previewInfo = new QLabel(this);
    m_previewInfo->setObjectName("hint");
    m_previewInfo->setWordWrap(true);
    previewLayout->addWidget(m_preview, 1);
    previewLayout->addWidget(m_previewInfo);
    outer->addWidget(previewCard, 2);

    // ---- 시그널 연결: 화면에서 바꾸면 AppState에 알린다
    auto selectedScheme = [this] { return static_cast<fpe::NamingScheme>(m_scheme->currentData().toInt()); };
    connect(m_dll, &PathEdit::pathChanged, this, [this](const QString& path) { m_state->setDll(path); });
    connect(m_database, &PathEdit::pathChanged, this, [this, selectedScheme](const QString& path) { m_state->setDatabase(path, selectedScheme()); });
    connect(m_scheme, &QComboBox::currentIndexChanged, this, [this, selectedScheme] {
        if (!m_state->databasePath().isEmpty()) m_state->setDatabase(m_state->databasePath(), selectedScheme());
    });
    connect(m_iType, &QComboBox::currentIndexChanged, this, [this] { m_state->setIType(m_iType->currentData().toInt()); });
    for (PathEdit* folder : {m_templates, m_output, m_reports}) connect(folder, &PathEdit::pathChanged, this, &SetupPage::updateFolders);
    connect(m_state, &AppState::setupChanged, this, &SetupPage::refresh);
    refresh();
}

void SetupPage::updateFolders() {
    AppState::Folders folders;
    folders.templates = m_templates->path();
    folders.output = m_output->path();
    folders.reports = m_reports->path();
    m_state->setFolders(folders);
}

void SetupPage::refresh() {
    const QSignalBlocker block1(m_scheme), block2(m_iType);  // 값을 채우는 동안 시그널이 다시 나가지 않게
    const AppState::DllStatus& dll = m_state->dll();
    m_dll->setPath(dll.path);
    m_database->setPath(m_state->databasePath());
    m_templates->setPath(m_state->folders().templates);
    m_output->setPath(m_state->folders().output);
    m_reports->setPath(m_state->folders().reports);
    m_scheme->setCurrentIndex(m_scheme->findData(static_cast<int>(m_state->namingScheme())));
    m_iType->setCurrentIndex(m_iType->findData(m_state->iType()));
    if (dll.path.isEmpty()) m_dllInfo->show(tr("DLL을 선택하세요."), StatusLabel::Kind::Neutral);
    else m_dllInfo->show(dll.message, dll.ok ? StatusLabel::Kind::Ok : StatusLabel::Kind::Error);
    if (m_state->databasePath().isEmpty()) m_databaseInfo->show(tr("지문 영상 폴더를 선택하세요."), StatusLabel::Kind::Neutral);
    else if (m_state->isDatabaseLoading()) m_databaseInfo->show(m_state->databaseInfo(), StatusLabel::Kind::Neutral);
    else m_databaseInfo->show(m_state->databaseInfo(), m_state->database() ? StatusLabel::Kind::Ok : StatusLabel::Kind::Error);
    updatePreview();
}

void SetupPage::updatePreview() {
    const auto db = m_state->database();
    if (!db) {
        m_preview->setPixmap({});
        m_preview->setText(m_state->isDatabaseLoading() ? tr("영상을 읽는 중입니다…") : tr("DB를 선택하면 첫 영상이 표시됩니다."));
        m_previewInfo->clear();
        return;
    }
    const fpe::Sample& sample = db->samples().front();
    const fpe::SensorProfile* sensor = fpe::SensorProfile::find(m_state->iType());
    fpe::GrayImage image;
    try {
        image = fpe::loadImage(sample.path, sensor ? sensor->width : 0, sensor ? sensor->height : 0);
    } catch (const fpe::ImageError& e) {
        m_preview->setPixmap({});
        m_preview->setText(uiText(e.what()));
        return;
    }
    const QImage view(image.pixels.data(), image.width, image.height, image.width, QImage::Format_Grayscale8);
    m_preview->setPixmap(QPixmap::fromImage(view.copy()).scaled(m_preview->size() - QSize(8, 8), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    QString info = tr("%1 · %2 × %3").arg(qs(sample.id)).arg(image.width).arg(image.height);
    if (sensor && (sensor->width != image.width || sensor->height != image.height))
        info += tr("  ⚠ iType %1 의 크기(%2 × %3)와 다릅니다").arg(sensor->iType).arg(sensor->width).arg(sensor->height);
    m_previewInfo->setText(info);
}

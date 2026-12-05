#include "SetupPage.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QPixmap>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "Card.h"
#include "Theme.h"
#include "eval/Errors.h"
#include "eval/Image.h"

SetupPage::SetupPage(AppState* state, QWidget* parent) : StepPage(parent), m_state(state) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ---- 알고리즘
    auto* algorithmCard = new Card(tr("평가 대상 알고리즘"), this, Card::Layout::Side);
    algorithmCard->setDescription(tr("KISA_Enroll · KISA_Attempt · KISA_Compare 함수가 있는 지문인식 DLL. 32비트 · 64비트 모두 평가할 수 있습니다."));
    auto* algorithmForm = makeForm(algorithmCard->body());
    m_dll = new PathEdit(PathEdit::Mode::OpenFile, tr("지문인식 DLL (*.dll)"), this);
    m_dll->setPlaceholder(tr("평가할 DLL 파일을 고르세요"));
    m_dllInfo = new StatusLabel(this);
    algorithmForm->addRow(tr("DLL 파일"), m_dll);
    algorithmForm->addRow(QString(), m_dllInfo);
    outer->addWidget(algorithmCard);

    // ---- 테스트 DB: 입력칸 오른쪽에 첫 영상 미리보기
    auto* databaseCard = new Card(tr("테스트 지문 DB"), this, Card::Layout::Side);
    databaseCard->setDescription(tr("손가락마다 여러 장씩 찍은 지문 영상 폴더. 예: FVC2002_DB3_B (손가락 10개 × 8장)"));
    auto* databaseRow = new QHBoxLayout(databaseCard->body());
    databaseRow->setContentsMargins(0, 0, 0, 0);
    databaseRow->setSpacing(Theme::space(Theme::Space::XL));
    auto* databaseFields = new QWidget(this);
    auto* databaseForm = makeForm(databaseFields);
    m_database = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_database->setPlaceholder(tr("지문 영상 폴더 (TIFF · BMP · PGM · RAW)"));
    m_scheme = new QComboBox(this);
    m_scheme->addItem(tr("자동 판별"), static_cast<int>(fpe::NamingScheme::Auto));
    m_scheme->addItem(tr("<손가락>_<순번>.확장자  (FVC: 101_1.tif)"), static_cast<int>(fpe::NamingScheme::SubjectUnderscore));
    m_scheme->addItem(tr("손가락별 하위 폴더"), static_cast<int>(fpe::NamingScheme::FolderPerSubject));
    m_scheme->setToolTip(tr("파일 이름이나 폴더로 어느 영상이 같은 손가락인지 알아냅니다. 보통은 자동 판별이면 됩니다."));
    m_iType = new QComboBox(this);
    for (const fpe::SensorProfile& sensor : fpe::SensorProfile::all())
        m_iType->addItem(tr("%1 · %2 · %3 × %4 · %5")
                             .arg(sensor.iType)
                             .arg(QString::fromUtf8(sensor.name))
                             .arg(sensor.width)
                             .arg(sensor.height)
                             .arg(uiText(sensor.description)),  // 센서 설명은 영어 원문 → 한국어
                         sensor.iType);
    m_iType->setToolTip(tr("알고리즘에 알려 주는 센서 종류. DB를 고르면 영상 크기를 보고 자동으로 맞춥니다."));
    m_databaseInfo = new StatusLabel(this);
    databaseForm->addRow(tr("DB 폴더"), m_database);
    databaseForm->addRow(tr("파일 이름 규칙"), m_scheme);
    databaseForm->addRow(tr("센서 종류 (iType)"), m_iType);
    databaseForm->addRow(QString(), m_databaseInfo);
    databaseRow->addWidget(databaseFields, 1);
    auto* previewColumn = new QVBoxLayout;
    previewColumn->setSpacing(Theme::space(Theme::Space::XS));
    m_preview = new QLabel(this);
    m_preview->setObjectName("preview");
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setWordWrap(true);
    m_preview->setFixedSize(168, 168);
    m_previewInfo = new QLabel(this);
    m_previewInfo->setObjectName("hint");
    m_previewInfo->setWordWrap(true);
    m_previewInfo->setFixedWidth(168);
    m_previewInfo->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    previewColumn->addWidget(m_preview);
    previewColumn->addWidget(m_previewInfo);
    previewColumn->addStretch(1);
    databaseRow->addLayout(previewColumn);
    outer->addWidget(databaseCard);

    // ---- 저장 폴더
    auto* folderCard = new Card(tr("저장 폴더"), this, Card::Layout::Side);
    folderCard->setDescription(tr("기본 위치를 그대로 써도 됩니다. 평가할 때마다 run_<날짜_시각> 폴더가 새로 생겨 이전 결과를 덮어쓰지 않습니다."));
    folderCard->setLast(true);
    auto* folderForm = makeForm(folderCard->body());
    m_templates = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_output = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_reports = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_reports->setPlaceholder(tr("비워 두면 평가 결과 폴더 안의 report 폴더"));
    m_templates->setToolTip(tr("알고리즘이 지문에서 뽑아낸 특징 데이터(템플릿) 파일"));
    m_output->setToolTip(tr("함수 호출 기록(로그), 시험 계획, 설정, 지표가 평가마다 run_<날짜_시각> 폴더로 저장됩니다"));
    folderForm->addRow(tr("템플릿"), m_templates);
    folderForm->addRow(tr("평가 결과"), m_output);
    folderForm->addRow(tr("리포트"), m_reports);
    outer->addWidget(folderCard);
    outer->addStretch(1);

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
    if (dll.path.isEmpty()) m_dllInfo->show(tr("먼저 평가할 DLL을 고르세요."), StatusLabel::Kind::Neutral);
    else m_dllInfo->show(dll.message, dll.ok ? StatusLabel::Kind::Ok : StatusLabel::Kind::Error);
    m_dll->setError(!dll.path.isEmpty() && !dll.ok);
    const bool dbError = !m_state->databasePath().isEmpty() && !m_state->isDatabaseLoading() && !m_state->database();
    if (m_state->databasePath().isEmpty()) m_databaseInfo->show(tr("지문 영상 폴더를 고르세요."), StatusLabel::Kind::Neutral);
    else if (m_state->isDatabaseLoading()) m_databaseInfo->show(m_state->databaseInfo(), StatusLabel::Kind::Neutral);
    else m_databaseInfo->show(m_state->databaseInfo(), dbError ? StatusLabel::Kind::Error : StatusLabel::Kind::Ok);
    m_database->setError(dbError);
    updatePreview();
}

void SetupPage::updatePreview() {
    const auto db = m_state->database();
    if (!db) {
        m_preview->setPixmap({});
        m_preview->setText(m_state->isDatabaseLoading() ? tr("영상을 읽는 중…") : tr("DB를 고르면\n첫 영상이 보입니다"));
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
        info += tr("\n! iType %1의 크기(%2 × %3)와 다름").arg(sensor->iType).arg(sensor->width).arg(sensor->height);
    m_previewInfo->setText(info);
}

QFormLayout* SetupPage::makeForm(QWidget* body) {
    auto* form = new QFormLayout(body);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(Theme::space(Theme::Space::M));
    form->setVerticalSpacing(Theme::space(Theme::Space::S));
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    return form;
}

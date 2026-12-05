#include "ReportPage.h"

#include <QApplication>
#include <QDesktopServices>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QUrl>
#include <QVBoxLayout>

#include "Card.h"
#include "Icons.h"
#include "MetricOptionsBox.h"
#include "Theme.h"
#include "eval/Errors.h"
#include "eval/ReportGenerator.h"

ReportPage::ReportPage(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(14);
    auto* left = new QVBoxLayout;
    left->setSpacing(14);

    // ---- 리포트 항목 (명세: 성능 리포트 항목 선택, 항목별 on/off)
    auto* itemCard = new Card(tr("리포트 항목"), this);
    itemCard->setDescription(tr("리포트에 넣을 지표와 그래프를 고릅니다. 끈 항목은 문서에서 빠집니다."));
    auto* grid = new QGridLayout(itemCard->body());
    grid->setContentsMargins(0, 0, 0, 0);
    struct Definition {
        const char* label;
        bool fpe::ReportItems::*field;
    };
    const Definition definitions[] = {
        {"평가 개요 (알고리즘·DB·규칙·환경)", &fpe::ReportItems::overview},
        {"FTE (등록 실패율)", &fpe::ReportItems::fte},
        {"FTA (인식 템플릿 실패율)", &fpe::ReportItems::fta},
        {"REJ (본인 · 타인 비교 거부율)", &fpe::ReportItems::rej},
        {"EER", &fpe::ReportItems::eer},
        {"EER*", &fpe::ReportItems::eerStar},
        {"ZeroFMR", &fpe::ReportItems::zeroFmr},
        {"ZeroFNMR", &fpe::ReportItems::zeroFnmr},
        {"FMR100", &fpe::ReportItems::fmr100},
        {"FMR1000", &fpe::ReportItems::fmr1000},
        {"등록 시간", &fpe::ReportItems::enrollTime},
        {"매칭 시간 (전체·본인·타인)", &fpe::ReportItems::matchTime},
        {"템플릿 크기 (평균·최대)", &fpe::ReportItems::templateSize},
        {"시도 횟수 (N_G, N_EF, N_MF …)", &fpe::ReportItems::counts},
        {"K-NBTC 인증 기준 판정", &fpe::ReportItems::verdict},
        {"DET 곡선", &fpe::ReportItems::det},
        {"점수 분포", &fpe::ReportItems::distribution},
        {"FMR(t) · FNMR(t) 곡선", &fpe::ReportItems::errorRates},
        {"ROC 곡선", &fpe::ReportItems::roc},
        {"오류 · 이상 동작 목록", &fpe::ReportItems::failures},
        {"부록: 적용 수식", &fpe::ReportItems::formulas},
    };
    int index = 0;
    for (const Definition& d : definitions) {
        auto* box = new QCheckBox(tr(d.label), this);
        box->setChecked(true);
        grid->addWidget(box, index % 11, index / 11);  // 두 열로 나누어 놓는다
        m_items.push_back({box, d.field});
        ++index;
    }
    auto* allRow = new QHBoxLayout;
    auto* selectAll = new QPushButton(tr("모두 선택"), this);
    auto* selectNone = new QPushButton(tr("모두 해제"), this);
    allRow->addWidget(selectAll);
    allRow->addWidget(selectNone);
    allRow->addStretch(1);
    grid->addLayout(allRow, 11, 0, 1, 2);
    left->addWidget(itemCard);

    // ---- 적용 수식 (명세: 특정 항목은 적용 수식 선택). 결과 화면의 선택과 같은 값이다.
    auto* formulaCard = new Card(tr("적용 수식"), this);
    auto* formulaLayout = new QVBoxLayout(formulaCard->body());
    formulaLayout->setContentsMargins(0, 0, 0, 0);
    formulaLayout->addWidget(new MetricOptionsBox(m_state, this));
    auto* formulaHint = new QLabel(tr("결과 화면에서 고른 수식과 같습니다. 리포트의 지표와 부록 \"적용 수식\"에 이 선택이 그대로 들어갑니다."), this);
    formulaHint->setObjectName("hint");
    formulaHint->setWordWrap(true);
    formulaLayout->addWidget(formulaHint);
    left->addWidget(formulaCard);

    // ---- 형식과 출력
    auto* formatCard = new Card(tr("형식 및 출력"), this);
    formatCard->setDescription(tr("만들 문서 형식과 제목, 저장 위치를 정합니다."));
    auto* form = new QFormLayout(formatCard->body());
    form->setContentsMargins(0, 0, 0, 0);
    m_html = new QCheckBox(tr("HTML (그래프 내장, 브라우저로 열람)"), this);
    m_docx = new QCheckBox(tr("MS Word (.docx, 그래프는 벡터 EMF)"), this);
    m_figures = new QCheckBox(tr("그래프를 SVG · PDF · EMF 벡터 파일로 별도 저장"), this);
    m_csv = new QCheckBox(tr("지표·오류 곡선 데이터 CSV"), this);
    for (QCheckBox* box : {m_html, m_docx, m_figures, m_csv}) box->setChecked(true);
    // 명세: 리포트에 넣은 그래프는 별도 저장이 필수다. HTML이나 Word를 고르면 그래프 저장을 끌 수 없게 한다.
    auto lockFigures = [this] {
        const bool report = m_html->isChecked() || m_docx->isChecked();
        if (report) m_figures->setChecked(true);
        m_figures->setEnabled(!report);
        m_figures->setToolTip(report ? tr("리포트에 넣은 그래프는 항상 벡터 파일로 별도 저장됩니다 (명세 요구사항)") : QString());
    };
    connect(m_html, &QCheckBox::toggled, this, lockFigures);
    connect(m_docx, &QCheckBox::toggled, this, lockFigures);
    lockFigures();
    m_title = new QLineEdit(tr("지문인식 알고리즘 성능 평가 리포트"), this);
    m_databaseLabel = new QLineEdit(this);
    m_databaseLabel->setPlaceholderText(tr("그래프 제목에 붙일 DB 이름 (기본: 폴더 이름)"));
    m_bins = new QSpinBox(this);
    m_bins->setRange(10, 500);
    m_bins->setValue(100);
    m_bins->setSuffix(tr(" 구간"));
    m_folder = new PathEdit(PathEdit::Mode::Folder, {}, this);
    m_folder->setPlaceholder(tr("기본: <평가 결과 폴더>/report"));
    form->addRow(tr("형식"), m_html);
    form->addRow(QString(), m_docx);
    form->addRow(QString(), m_figures);
    form->addRow(QString(), m_csv);
    form->addRow(tr("제목"), m_title);
    form->addRow(tr("DB 표시 이름"), m_databaseLabel);
    form->addRow(tr("점수 분포 구간"), m_bins);
    form->addRow(tr("저장 폴더"), m_folder);
    left->addWidget(formatCard);
    left->addStretch(1);
    outer->addLayout(left, 3);

    // ---- 만들어진 파일
    auto* outputCard = new Card(tr("생성된 파일"), this);
    outputCard->setDescription(tr("\"리포트 만들기\"를 누르면 여기에 파일이 나옵니다. 두 번 클릭하면 열립니다."));
    auto* outputLayout = new QVBoxLayout(outputCard->body());
    outputLayout->setContentsMargins(0, 0, 0, 0);
    auto* buttons = new QHBoxLayout;
    m_generate = new QPushButton(Icons::make(Icons::Kind::Document, Theme::color(Theme::Role::Card)), tr("리포트 만들기"), this);
    m_generate->setObjectName("primary");
    m_openFolder = new QPushButton(Icons::make(Icons::Kind::Folder), tr("폴더 열기"), this);
    buttons->addWidget(m_generate);
    buttons->addWidget(m_openFolder);
    buttons->addStretch(1);
    m_status = new StatusLabel(this);
    m_files = new QListWidget(this);
    m_files->setToolTip(tr("두 번 클릭하면 파일을 엽니다"));
    outputLayout->addLayout(buttons);
    outputLayout->addWidget(m_status);
    outputLayout->addWidget(m_files, 1);
    outer->addWidget(outputCard, 2);

    connect(selectAll, &QPushButton::clicked, this, [this] {
        for (Item& item : m_items) item.box->setChecked(true);
    });
    connect(selectNone, &QPushButton::clicked, this, [this] {
        for (Item& item : m_items) item.box->setChecked(false);
    });
    connect(m_generate, &QPushButton::clicked, this, &ReportPage::generate);
    connect(m_openFolder, &QPushButton::clicked, this, [this] {
        if (m_state->result().valid()) QDesktopServices::openUrl(QUrl::fromLocalFile(reportFolder()));
    });
    connect(m_files, &QListWidget::itemDoubleClicked, this,
            [](QListWidgetItem* item) { QDesktopServices::openUrl(QUrl::fromLocalFile(item->data(Qt::UserRole).toString())); });
    connect(m_state, &AppState::resultChanged, this, &ReportPage::refresh);
    refresh();
}

// 리포트를 저장할 폴더: 이 화면에서 고른 폴더 > 1단계의 리포트 폴더/<평가 이름> > <평가 결과 폴더>/report
QString ReportPage::reportFolder() const {
    const fpe::RunResult& run = *m_state->result().run;
    if (!m_folder->path().isEmpty()) return m_folder->path();
    if (!m_state->folders().reports.isEmpty()) return pathq(qpath(m_state->folders().reports) / run.runDir.filename());
    return pathq(run.runDir / "report");
}

void ReportPage::refresh() {
    const bool haveResult = m_state->result().valid();
    m_generate->setEnabled(haveResult);
    m_openFolder->setEnabled(haveResult);
    m_files->clear();
    if (haveResult) m_status->show(tr("평가 결과: %1").arg(pathq(m_state->result().run->runDir)), StatusLabel::Kind::Neutral);
    else m_status->show(tr("평가 결과가 없습니다. 3단계에서 평가를 실행하거나 결과 화면에서 이전 결과를 불러오세요."), StatusLabel::Kind::Neutral);
}

void ReportPage::generate() {
    const AppState::Result& result = m_state->result();
    if (!result.valid()) return;
    fpe::ReportOptions options;
    for (const Item& item : m_items) options.items.*(item.field) = item.box->isChecked();  // 멤버 포인터로 해당 항목을 켜고 끈다
    options.html = m_html->isChecked();
    options.docx = m_docx->isChecked();
    options.figures = m_figures->isChecked();
    options.dataCsv = m_csv->isChecked();
    options.title = us(m_title->text().trimmed().isEmpty() ? tr("지문인식 알고리즘 성능 평가 리포트") : m_title->text().trimmed());
    options.databaseLabel = us(m_databaseLabel->text().trimmed());
    options.histogramBins = m_bins->value();
    if (!m_folder->path().isEmpty() || !m_state->folders().reports.isEmpty()) options.dir = qpath(reportFolder());
    if (!options.html && !options.docx && !options.figures && !options.dataCsv) {
        QMessageBox::information(this, tr("리포트"), tr("생성할 형식을 하나 이상 선택하세요."));
        return;
    }

    m_files->clear();
    fpe::ReportFiles files;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        files = fpe::ReportGenerator(*result.db, *result.plan, *result.run, m_state->metrics()).generate(options);
        QApplication::restoreOverrideCursor();
    } catch (const fpe::EvalError& e) {
        QApplication::restoreOverrideCursor();
        m_status->show(uiText(e.what()), StatusLabel::Kind::Error);
        return;
    }
    QStringList made;
    for (const fpe::fs::path& file : files.all) {
        auto* item = new QListWidgetItem(pathq(file.filename()) + "   —   " + pathq(file.parent_path()), m_files);
        item->setData(Qt::UserRole, pathq(file));
        made << pathq(file);
    }
    m_state->setReportFiles(made);  // 사이드바 5단계에 "완료" 표시
    m_status->show(tr("파일 %1개를 만들었습니다. 두 번 클릭하면 열립니다.").arg(files.all.size()), StatusLabel::Kind::Ok);
    if (!files.html.empty()) QDesktopServices::openUrl(QUrl::fromLocalFile(pathq(files.html)));
}

#include "ReportPage.h"

#include <QApplication>
#include <QDesktopServices>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QUrl>
#include <QVBoxLayout>

ReportPage::ReportPage(AppState* state, QWidget* parent) : QWidget(parent), st_(state) {
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(14);
    auto* left = new QVBoxLayout;
    left->setSpacing(14);

    // ---- items
    auto* ic = new Card(tr("리포트 항목"), this);
    auto* g = new QGridLayout(ic->body());
    g->setContentsMargins(0, 0, 0, 0);
    struct Def { const char* label; bool fpe::ReportItems::*field; };
    const Def defs[] = {
        {"평가 개요 (알고리즘·DB·규칙·환경)", &fpe::ReportItems::overview},
        {"FTE (등록 실패율)", &fpe::ReportItems::fte},
        {"FTA (인식 템플릿 실패율)", &fpe::ReportItems::fta},
        {"REJ genuine / impostor", &fpe::ReportItems::rej},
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
        {"FMR(t) / FNMR(t) 곡선", &fpe::ReportItems::errorRates},
        {"ROC 곡선", &fpe::ReportItems::roc},
        {"오류 및 이상 동작 목록", &fpe::ReportItems::failures},
        {"부록: 적용 수식", &fpe::ReportItems::formulas},
    };
    int i = 0;
    for (const auto& d : defs) {
        auto* b = new QCheckBox(tr(d.label), this);
        b->setChecked(true);
        g->addWidget(b, i % 11, i / 11);
        items_.push_back({b, d.field});
        ++i;
    }
    auto* allRow = new QHBoxLayout;
    auto* all = new QPushButton(tr("모두 선택"), this);
    auto* none = new QPushButton(tr("모두 해제"), this);
    allRow->addWidget(all);
    allRow->addWidget(none);
    allRow->addStretch(1);
    g->addLayout(allRow, 11, 0, 1, 2);
    left->addWidget(ic);

    // ---- format
    auto* fc = new Card(tr("형식 및 출력"), this);
    auto* ff = new QFormLayout(fc->body());
    ff->setContentsMargins(0, 0, 0, 0);
    html_ = new QCheckBox(tr("HTML (그래프 내장, 브라우저로 열람)"), this);
    docx_ = new QCheckBox(tr("MS Word (.docx, 그래프는 벡터 EMF)"), this);
    figures_ = new QCheckBox(tr("그래프를 SVG · PDF · EMF 벡터 파일로 별도 저장"), this);
    csv_ = new QCheckBox(tr("지표·오류 곡선 데이터 CSV"), this);
    for (QCheckBox* c : {html_, docx_, figures_, csv_}) c->setChecked(true);
    title_ = new QLineEdit(tr("지문인식 알고리즘 성능 평가 리포트"), this);
    dbLabel_ = new QLineEdit(this);
    dbLabel_->setPlaceholderText(tr("그래프 제목에 붙일 DB 이름 (기본: 폴더 이름)"));
    bins_ = new QSpinBox(this);
    bins_->setRange(10, 500);
    bins_->setValue(100);
    bins_->setSuffix(tr(" 구간"));
    dir_ = new PathEdit(PathEdit::Mode::Folder, {}, this);
    dir_->setPlaceholder(tr("기본: <평가 결과 폴더>/report"));
    ff->addRow(tr("형식"), html_);
    ff->addRow(QString(), docx_);
    ff->addRow(QString(), figures_);
    ff->addRow(QString(), csv_);
    ff->addRow(tr("제목"), title_);
    ff->addRow(tr("DB 표시 이름"), dbLabel_);
    ff->addRow(tr("점수 분포 구간"), bins_);
    ff->addRow(tr("저장 폴더"), dir_);
    left->addWidget(fc);
    left->addStretch(1);
    outer->addLayout(left, 3);

    // ---- output
    auto* oc = new Card(tr("생성된 파일"), this);
    auto* ol = new QVBoxLayout(oc->body());
    ol->setContentsMargins(0, 0, 0, 0);
    auto* br = new QHBoxLayout;
    generate_ = new QPushButton(tr("리포트 생성"), this);
    generate_->setObjectName("primary");
    openDir_ = new QPushButton(tr("폴더 열기"), this);
    br->addWidget(generate_);
    br->addWidget(openDir_);
    br->addStretch(1);
    status_ = new StatusLabel(this);
    files_ = new QListWidget(this);
    files_->setToolTip(tr("두 번 클릭하면 파일을 엽니다"));
    ol->addLayout(br);
    ol->addWidget(status_);
    ol->addWidget(files_, 1);
    outer->addWidget(oc, 2);

    connect(all, &QPushButton::clicked, this, [this] { for (auto& it : items_) it.box->setChecked(true); });
    connect(none, &QPushButton::clicked, this, [this] { for (auto& it : items_) it.box->setChecked(false); });
    connect(generate_, &QPushButton::clicked, this, &ReportPage::generate);
    connect(openDir_, &QPushButton::clicked, this, [this] {
        if (!st_->result) return;
        const QString d = !dir_->path().isEmpty()        ? dir_->path()
                          : !st_->reportDir.isEmpty()      ? pathq(qpath(st_->reportDir) / st_->result->runDir.filename())
                                                           : pathq(st_->result->runDir / "report");
        QDesktopServices::openUrl(QUrl::fromLocalFile(d));
    });
    connect(files_, &QListWidget::itemDoubleClicked, this,
            [](QListWidgetItem* it) { QDesktopServices::openUrl(QUrl::fromLocalFile(it->data(Qt::UserRole).toString())); });
    connect(st_, &AppState::resultChanged, this, &ReportPage::refresh);
    refresh();
}

void ReportPage::refresh() {
    const bool have = st_->result && st_->result->error.empty();
    generate_->setEnabled(have);
    openDir_->setEnabled(have);
    files_->clear();
    if (have) status_->show(tr("평가 결과: %1").arg(pathq(st_->result->runDir)), StatusLabel::Kind::Neutral);
    else status_->show(tr("먼저 평가를 실행하세요."), StatusLabel::Kind::Neutral);
}

void ReportPage::generate() {
    if (!st_->result || !st_->resultPlan || !st_->resultDb) return;
    fpe::ReportOptions o;
    for (const auto& it : items_) o.items.*(it.field) = it.box->isChecked();
    o.html = html_->isChecked();
    o.docx = docx_->isChecked();
    o.figures = figures_->isChecked();
    o.dataCsv = csv_->isChecked();
    o.title = us(title_->text().trimmed().isEmpty() ? tr("지문인식 알고리즘 성능 평가 리포트") : title_->text().trimmed());
    o.databaseLabel = us(dbLabel_->text().trimmed());
    o.histogramBins = bins_->value();
    if (!dir_->path().isEmpty()) o.dir = qpath(dir_->path());
    else if (!st_->reportDir.isEmpty()) o.dir = qpath(st_->reportDir) / st_->result->runDir.filename();
    if (!o.html && !o.docx && !o.figures && !o.dataCsv) {
        QMessageBox::information(this, tr("리포트"), tr("생성할 형식을 하나 이상 선택하세요."));
        return;
    }
    fpe::ReportFiles files;
    std::string err;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = fpe::writeReport(*st_->resultDb, *st_->resultPlan, *st_->result, st_->metrics, o, files, &err);
    QApplication::restoreOverrideCursor();
    files_->clear();
    if (!ok) {
        status_->show(qs(err), StatusLabel::Kind::Error);
        return;
    }
    for (const auto& f : files.all) {
        auto* it = new QListWidgetItem(pathq(f.filename()) + "   —   " + pathq(f.parent_path()), files_);
        it->setData(Qt::UserRole, pathq(f));
    }
    status_->show(tr("%1개 파일을 생성했습니다. 두 번 클릭하면 열립니다.").arg(files.all.size()), StatusLabel::Kind::Ok);
    if (!files.html.empty()) QDesktopServices::openUrl(QUrl::fromLocalFile(pathq(files.html)));
}

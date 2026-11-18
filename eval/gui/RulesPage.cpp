#include "RulesPage.h"

#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QRandomGenerator>
#include <QRegularExpressionValidator>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace {
constexpr int kPreviewRows = 300;
}

RulesPage::RulesPage(AppState* state, QWidget* parent) : QWidget(parent), st_(state) {
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* left = new QVBoxLayout;
    left->setSpacing(14);

    // ---- rules
    auto* rc = new Card(tr("시험 규칙"), this);
    auto* g = new QGridLayout(rc->body());
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(10);
    preset_ = new QComboBox(this);
    preset_->addItem(tr("FVC 프로토콜 (본인 i<j 전체, 타인 첫 장끼리)"));
    preset_->addItem(tr("전체 조합 (모든 순서쌍)"));
    preset_->addItem(tr("손가락당 1장 등록 + 나머지 전부 비교"));
    preset_->addItem(tr("사용자 정의"));

    enroll_ = new QComboBox(this);
    enroll_->addItems({tr("모든 영상 등록"), tr("손가락별 첫 영상"), tr("지정 순번"), tr("손가락별 무작위 k장")});
    enrollIdx_ = new QLineEdit("1", this);
    enrollIdx_->setValidator(new QRegularExpressionValidator(QRegularExpression("^\\d+(\\s*,\\s*\\d+)*$"), this));
    enrollIdx_->setToolTip(tr("등록할 순번 (예: 1,2)"));
    enrollK_ = new QSpinBox(this);
    enrollK_->setRange(1, 1000);
    enrollK_->setPrefix("k = ");

    genuine_ = new QComboBox(this);
    genuine_->addItems({tr("수행 안 함"), tr("모든 조합 (순서쌍)"), tr("모든 조합 (중복 제거, i<j)"), tr("등록당 무작위 k개")});
    genuineK_ = new QSpinBox(this);
    genuineK_->setRange(1, 100000);
    genuineK_->setPrefix("k = ");

    impostor_ = new QComboBox(this);
    impostor_->addItems({tr("수행 안 함"), tr("모든 조합"), tr("첫 영상끼리"), tr("지정 순번끼리"), tr("등록당 무작위 k개")});
    impostorIdx_ = new QSpinBox(this);
    impostorIdx_->setRange(1, 1000);
    impostorIdx_->setPrefix(tr("순번 "));
    impostorK_ = new QSpinBox(this);
    impostorK_->setRange(1, 1000000);
    impostorK_->setPrefix("k = ");
    symmetric_ = new QCheckBox(tr("대칭 중복 제외 (A-B를 했으면 B-A 생략)"), this);

    shuffle_ = new QCheckBox(tr("실행 순서 무작위화 (알고리즘이 순서로 쌍을 유추하지 못하게)"), this);
    seed_ = new QLineEdit(this);
    seed_->setValidator(new QRegularExpressionValidator(QRegularExpression("^\\d{1,19}$"), this));
    newSeed_ = new QPushButton(tr("새 seed"), this);

    int r = 0;
    g->addWidget(new QLabel(tr("규칙 묶음")), r, 0);
    g->addWidget(preset_, r++, 1, 1, 3);
    g->addWidget(new QLabel(tr("등록")), r, 0);
    g->addWidget(enroll_, r, 1);
    g->addWidget(enrollIdx_, r, 2);
    g->addWidget(enrollK_, r++, 3);
    g->addWidget(new QLabel(tr("본인 비교")), r, 0);
    g->addWidget(genuine_, r, 1);
    g->addWidget(genuineK_, r++, 3);
    g->addWidget(new QLabel(tr("타인 비교")), r, 0);
    g->addWidget(impostor_, r, 1);
    g->addWidget(impostorIdx_, r, 2);
    g->addWidget(impostorK_, r++, 3);
    g->addWidget(symmetric_, r++, 1, 1, 3);
    g->addWidget(shuffle_, r++, 1, 1, 3);
    auto* seedRow = new QHBoxLayout;
    seedRow->addWidget(seed_, 1);
    seedRow->addWidget(newSeed_);
    g->addWidget(new QLabel(tr("seed")), r, 0);
    g->addLayout(seedRow, r++, 1, 1, 3);
    g->setColumnStretch(1, 1);
    auto* hint = new QLabel(tr("같은 seed와 규칙이면 무작위 조합과 실행 순서가 항상 같게 재현됩니다. "
                               "자기 자신과의 비교(같은 영상)는 규칙과 무관하게 제외됩니다."), this);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    g->addWidget(hint, r++, 0, 1, 4);
    left->addWidget(rc);

    // ---- file
    auto* fc = new Card(tr("계획 파일 (재현 · 부분 평가)"), this);
    auto* fl = new QVBoxLayout(fc->body());
    fl->setContentsMargins(0, 0, 0, 0);
    auto* br = new QHBoxLayout;
    save_ = new QPushButton(tr("계획 저장…"), this);
    load_ = new QPushButton(tr("계획/비교쌍 불러오기…"), this);
    useRules_ = new QPushButton(tr("규칙으로 되돌리기"), this);
    br->addWidget(save_);
    br->addWidget(load_);
    br->addWidget(useRules_);
    br->addStretch(1);
    fl->addLayout(br);
    source_ = new StatusLabel(this);
    fl->addWidget(source_);
    auto* fh = new QLabel(tr("불러오기는 저장한 계획(실행 순서 포함)을 그대로 재현하거나, "
                             "'enroll,probe' 형식의 비교쌍 목록 파일로 일부 조합만 평가할 때 사용합니다."), this);
    fh->setObjectName("hint");
    fh->setWordWrap(true);
    fl->addWidget(fh);
    left->addWidget(fc);

    // ---- partial evaluation by execution order
    auto* pc0 = new Card(tr("부분 평가 (실행 순번 범위)"), this);
    auto* pg = new QHBoxLayout(pc0->body());
    pg->setContentsMargins(0, 0, 0, 0);
    partial_ = new QCheckBox(tr("비교 순번"), this);
    partialFirst_ = new QSpinBox(this);
    partialLast_ = new QSpinBox(this);
    for (QSpinBox* sb : {partialFirst_, partialLast_}) {
        sb->setRange(1, 1);
        sb->setGroupSeparatorShown(true);
        sb->setEnabled(false);
    }
    partialInfo_ = new QLabel(this);
    partialInfo_->setObjectName("hint");
    pg->addWidget(partial_);
    pg->addWidget(partialFirst_);
    pg->addWidget(new QLabel("~", this));
    pg->addWidget(partialLast_);
    pg->addWidget(partialInfo_, 1);
    left->addWidget(pc0);
    left->addStretch(1);
    outer->addLayout(left, 3);

    // ---- preview
    auto* pc = new Card(tr("시험 계획"), this);
    auto* pl = new QVBoxLayout(pc->body());
    pl->setContentsMargins(0, 0, 0, 0);
    summary_ = new QLabel(this);
    summary_->setObjectName("summary");
    summary_->setWordWrap(true);
    preview_ = new QTableWidget(0, 4, this);
    preview_->setHorizontalHeaderLabels({tr("순서"), tr("구분"), tr("등록 영상"), tr("인식 영상")});
    preview_->verticalHeader()->hide();
    preview_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    preview_->setSelectionBehavior(QAbstractItemView::SelectRows);
    preview_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    preview_->setAlternatingRowColors(true);
    pl->addWidget(summary_);
    pl->addWidget(preview_, 1);
    outer->addWidget(pc, 2);

    connect(preset_, &QComboBox::activated, this, &RulesPage::applyPreset);
    for (QComboBox* c : {enroll_, genuine_, impostor_})
        connect(c, &QComboBox::currentIndexChanged, this, &RulesPage::rulesFromControls);
    for (QSpinBox* s : {enrollK_, genuineK_, impostorIdx_, impostorK_})
        connect(s, &QSpinBox::valueChanged, this, &RulesPage::rulesFromControls);
    for (QCheckBox* c : {symmetric_, shuffle_}) connect(c, &QCheckBox::toggled, this, &RulesPage::rulesFromControls);
    connect(enrollIdx_, &QLineEdit::editingFinished, this, &RulesPage::rulesFromControls);
    connect(seed_, &QLineEdit::editingFinished, this, &RulesPage::rulesFromControls);
    connect(newSeed_, &QPushButton::clicked, this, [this] {
        seed_->setText(QString::number(QRandomGenerator::global()->bounded(1000000000u)));
        rulesFromControls();
    });
    connect(save_, &QPushButton::clicked, this, [this] {
        if (!st_->plan || !st_->db) return;
        QString f = QFileDialog::getSaveFileName(this, tr("시험 계획 저장"), st_->outputDir + "/plan.csv", tr("CSV (*.csv)"));
        if (f.isEmpty()) return;
        std::string err;
        if (!fpe::savePlan(*st_->plan, *st_->db, qpath(f), &err)) QMessageBox::warning(this, tr("저장 실패"), qs(err));
    });
    connect(load_, &QPushButton::clicked, this, [this] {
        QString f = QFileDialog::getOpenFileName(this, tr("계획 / 비교쌍 파일"), st_->outputDir, tr("CSV (*.csv *.txt)"));
        if (f.isEmpty()) return;
        QString err;
        if (!st_->loadPlanFile(f, &err)) QMessageBox::warning(this, tr("불러오기 실패"), err);
    });
    connect(useRules_, &QPushButton::clicked, this, [this] { st_->regeneratePlan(); });
    auto applyPartial = [this] {
        partialFirst_->setEnabled(partial_->isChecked());
        partialLast_->setEnabled(partial_->isChecked());
        if (partialLast_->value() < partialFirst_->value()) partialLast_->setValue(partialFirst_->value());
        st_->setPartial(partial_->isChecked(), partialFirst_->value(), partialLast_->value());
    };
    connect(partial_, &QCheckBox::toggled, this, applyPartial);
    connect(partialFirst_, &QSpinBox::editingFinished, this, applyPartial);
    connect(partialLast_, &QSpinBox::editingFinished, this, applyPartial);
    connect(st_, &AppState::planChanged, this, &RulesPage::refreshPlan);

    controlsFromRules();
    preset_->setCurrentIndex(0);
    refreshPlan();
}

void RulesPage::applyPreset(int index) {
    if (index >= 3) return;  // custom: keep current controls
    const fpe::PlanPreset p[] = {fpe::PlanPreset::FvcProtocol, fpe::PlanPreset::AllPairs, fpe::PlanPreset::KnbtcLike};
    const uint64_t seed = st_->rules.seed;
    st_->rules = fpe::presetRules(p[index]);
    st_->rules.seed = seed;
    controlsFromRules();
    st_->regeneratePlan();
}

void RulesPage::controlsFromRules() {
    updating_ = true;
    const fpe::PlanRules& r = st_->rules;
    enroll_->setCurrentIndex(static_cast<int>(r.enroll));
    QStringList idx;
    for (int i : r.enrollIndices) idx << QString::number(i);
    enrollIdx_->setText(idx.join(","));
    enrollK_->setValue(r.enrollRandomK);
    genuine_->setCurrentIndex(static_cast<int>(r.genuine));
    genuineK_->setValue(r.genuineRandomK);
    impostor_->setCurrentIndex(static_cast<int>(r.impostor));
    impostorIdx_->setValue(r.impostorIndex);
    impostorK_->setValue(r.impostorRandomK);
    symmetric_->setChecked(r.impostorSymmetric);
    shuffle_->setChecked(r.shuffleOrder);
    seed_->setText(QString::number(r.seed));
    updating_ = false;
    updateEnabled();
}

void RulesPage::rulesFromControls() {
    if (updating_) return;
    fpe::PlanRules& r = st_->rules;
    r.enroll = static_cast<fpe::PlanRules::Enroll>(enroll_->currentIndex());
    r.enrollIndices.clear();
    for (const QString& s : enrollIdx_->text().split(',', Qt::SkipEmptyParts)) r.enrollIndices.push_back(s.trimmed().toInt());
    r.enrollRandomK = enrollK_->value();
    r.genuine = static_cast<fpe::PlanRules::Genuine>(genuine_->currentIndex());
    r.genuineRandomK = genuineK_->value();
    r.impostor = static_cast<fpe::PlanRules::Impostor>(impostor_->currentIndex());
    r.impostorIndex = impostorIdx_->value();
    r.impostorRandomK = impostorK_->value();
    r.impostorSymmetric = symmetric_->isChecked();
    r.shuffleOrder = shuffle_->isChecked();
    r.seed = seed_->text().toULongLong();
    preset_->setCurrentIndex(3);  // edited by hand
    updateEnabled();
    st_->regeneratePlan();
}

void RulesPage::updateEnabled() {
    enrollIdx_->setEnabled(enroll_->currentIndex() == 2);
    enrollK_->setEnabled(enroll_->currentIndex() == 3);
    genuineK_->setEnabled(genuine_->currentIndex() == 3);
    impostorIdx_->setEnabled(impostor_->currentIndex() == 3);
    impostorK_->setEnabled(impostor_->currentIndex() == 4);
}

void RulesPage::refreshPlan() {
    const bool fromFile = !st_->planFile.isEmpty();
    for (QWidget* w : std::initializer_list<QWidget*>{preset_, enroll_, genuine_, impostor_, enrollIdx_, enrollK_, genuineK_,
                                                     impostorIdx_, impostorK_, symmetric_, shuffle_, seed_, newSeed_})
        w->setEnabled(!fromFile);
    if (!fromFile) updateEnabled();
    useRules_->setVisible(fromFile);
    save_->setEnabled(st_->plan != nullptr);
    if (fromFile) source_->show(tr("파일에서 불러온 계획: %1").arg(st_->planFile), StatusLabel::Kind::Warning);
    else source_->show(tr("규칙으로 생성한 계획"), StatusLabel::Kind::Neutral);

    {
        const size_t total = st_->basePlan ? st_->basePlan->comparisons.size() : 0;
        const QSignalBlocker b1(partialFirst_), b2(partialLast_), b3(partial_);
        const int maxv = static_cast<int>(std::max<size_t>(1, total));
        partialFirst_->setRange(1, maxv);
        partialLast_->setRange(1, maxv);
        partial_->setChecked(st_->partial);
        partialFirst_->setValue(static_cast<int>(st_->partialFirst));
        partialLast_->setValue(st_->partialLast ? static_cast<int>(st_->partialLast) : maxv);
        partialInfo_->setText(tr("전체 %1회 중 지정 구간만 실행 (예: 10001 ~ 20000)").arg(total));
    }
    preview_->setRowCount(0);
    if (!st_->plan || !st_->db) {
        summary_->setText(tr("테스트 DB를 선택하면 시험 계획이 만들어집니다."));
        return;
    }
    const fpe::Plan& p = *st_->plan;
    QString extra;
    if (st_->partial) extra += tr("<br><span style='color:#b25e09'>부분 평가: %1 ~ %2번 비교만 실행</span>").arg(st_->partialFirst).arg(st_->partialLast);
    if (p.excludedIdentical) extra += tr("<br><span style='color:#b25e09'>내용이 같은 영상끼리의 비교 %1건 제외</span>").arg(p.excludedIdentical);
    summary_->setText(tr("<b>등록</b> %1 · <b>인식</b> %2 템플릿<br><b>본인 비교</b> %3 · <b>타인 비교</b> %4 · <b>총</b> %5회%6")
                          .arg(p.enrollSamples.size())
                          .arg(p.probeSamples.size())
                          .arg(p.genuineCount())
                          .arg(p.impostorCount())
                          .arg(p.comparisons.size())
                          .arg(extra));
    const int n = static_cast<int>(std::min<size_t>(p.comparisons.size(), kPreviewRows));
    preview_->setRowCount(n);
    const auto& S = st_->db->samples();
    for (int i = 0; i < n; ++i) {
        const auto& c = p.comparisons[i];
        preview_->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
        auto* k = new QTableWidgetItem(c.genuine ? tr("본인") : tr("타인"));
        k->setForeground(c.genuine ? QColor("#18794e") : QColor("#b42318"));
        preview_->setItem(i, 1, k);
        preview_->setItem(i, 2, new QTableWidgetItem(qs(S[c.enroll].id)));
        preview_->setItem(i, 3, new QTableWidgetItem(qs(S[c.probe].id)));
    }
}

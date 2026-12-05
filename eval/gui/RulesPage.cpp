#include "RulesPage.h"

#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QRandomGenerator>
#include <QRegularExpressionValidator>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "Card.h"
#include "FieldHint.h"
#include "Icons.h"
#include "TextFormat.h"
#include "Theme.h"
#include "eval/Errors.h"
#include "eval/PlanFile.h"

namespace {
constexpr int kPreviewRows = 300;  // 미리보기 표에 보여 줄 최대 줄 수
const fpe::PlanRules::Preset kPresets[] = {fpe::PlanRules::Preset::FvcProtocol, fpe::PlanRules::Preset::AllPairs,
                                           fpe::PlanRules::Preset::KnbtcLike};
constexpr int kCustomPreset = 3;
}  // namespace

RulesPage::RulesPage(AppState* state, QWidget* parent) : StepPage(parent), m_state(state) {
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(Theme::space(Theme::Space::XXL));  // 왼쪽(규칙)과 오른쪽(계획) 사이
    auto* left = new QVBoxLayout;
    left->setSpacing(0);  // 구획 사이는 구획 자신의 여백과 가는 선

    // ---- 시험 규칙
    auto* rulesCard = new Card(tr("시험 규칙"), this);
    rulesCard->setDescription(tr("\"규칙 묶음\"에서 자주 쓰는 방식을 고르거나, 아래 항목을 직접 바꿉니다. 처음이면 FVC 프로토콜을 권장합니다."));
    auto* grid = new QGridLayout(rulesCard->body());
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(Theme::space(Theme::Space::M));
    grid->setVerticalSpacing(Theme::space(Theme::Space::S));
    m_preset = new QComboBox(this);
    m_preset->addItems({tr("FVC 프로토콜 (본인 i<j 전체, 타인 첫 장끼리)"), tr("전체 조합 (모든 순서쌍)"),
                        tr("손가락당 1장 등록 + 나머지 전부 비교"), tr("사용자 정의")});

    // 콤보 상자 항목 순서 = PlanRules 의 enum 순서
    m_enroll = new QComboBox(this);
    m_enroll->addItems({tr("모든 영상 등록"), tr("손가락별 첫 영상"), tr("지정 순번"), tr("손가락별 무작위 k장")});
    m_enrollIndices = new QLineEdit("1", this);
    m_enrollIndices->setValidator(new QRegularExpressionValidator(QRegularExpression("^\\d+(\\s*,\\s*\\d+)*$"), this));
    m_enrollIndices->setToolTip(tr("등록할 순번 (예: 1,2)"));
    m_enrollK = new QSpinBox(this);
    m_enrollK->setRange(1, 1000);
    m_enrollK->setPrefix("k = ");

    m_genuine = new QComboBox(this);
    m_genuine->addItems({tr("수행 안 함"), tr("모든 조합 (순서쌍)"), tr("모든 조합 (중복 제거, i<j)"), tr("등록당 무작위 k개")});
    m_genuineK = new QSpinBox(this);
    m_genuineK->setRange(1, 100000);
    m_genuineK->setPrefix("k = ");

    m_impostor = new QComboBox(this);
    m_impostor->addItems({tr("수행 안 함"), tr("모든 조합"), tr("첫 영상끼리"), tr("지정 순번끼리"), tr("등록당 무작위 k개")});
    m_impostorIndex = new QSpinBox(this);
    m_impostorIndex->setRange(1, 1000);
    m_impostorIndex->setPrefix(tr("순번 "));
    m_impostorK = new QSpinBox(this);
    m_impostorK->setRange(1, 1000000);
    m_impostorK->setPrefix("k = ");
    m_symmetric = new QCheckBox(tr("대칭 중복 제외 (A-B를 했으면 B-A 생략)"), this);

    m_shuffle = new QCheckBox(tr("실행 순서 무작위화 (알고리즘이 순서로 쌍을 유추하지 못하게)"), this);
    m_seed = new QLineEdit(this);
    m_seed->setValidator(new QRegularExpressionValidator(QRegularExpression("^\\d{1,19}$"), this));
    m_seed->setToolTip(tr("무작위 조합과 실행 순서를 정하는 수. 같은 시드와 규칙이면 계획이 항상 같습니다."));
    m_newSeed = new QPushButton(tr("새 시드"), this);

    int row = 0;
    grid->addWidget(new QLabel(tr("규칙 묶음")), row, 0);
    grid->addWidget(m_preset, row++, 1, 1, 3);
    grid->addWidget(new QLabel(tr("등록")), row, 0);
    grid->addWidget(m_enroll, row, 1);
    grid->addWidget(m_enrollIndices, row, 2);
    grid->addWidget(m_enrollK, row++, 3);
    grid->addWidget(new FieldHint(tr("등록 템플릿(기준 지문)을 만들 영상을 고릅니다."), this), row++, 1, 1, 3);
    grid->addWidget(new QLabel(tr("본인 비교")), row, 0);
    grid->addWidget(m_genuine, row, 1);
    grid->addWidget(m_genuineK, row++, 3);
    grid->addWidget(new FieldHint(tr("같은 손가락의 다른 영상과 비교 → 본인을 잘못 거부하는 비율(FNMR)을 잽니다."), this), row++, 1, 1, 3);
    grid->addWidget(new QLabel(tr("타인 비교")), row, 0);
    grid->addWidget(m_impostor, row, 1);
    grid->addWidget(m_impostorIndex, row, 2);
    grid->addWidget(m_impostorK, row++, 3);
    grid->addWidget(new FieldHint(tr("다른 손가락의 영상과 비교 → 타인을 잘못 받아들이는 비율(FMR)을 잽니다."), this), row++, 1, 1, 3);
    grid->addWidget(m_symmetric, row++, 1, 1, 3);
    grid->addWidget(m_shuffle, row++, 1, 1, 3);
    auto* seedRow = new QHBoxLayout;
    seedRow->addWidget(m_seed, 1);
    seedRow->addWidget(m_newSeed);
    grid->addWidget(new QLabel(tr("시드 (seed)")), row, 0);
    grid->addLayout(seedRow, row++, 1, 1, 3);
    grid->setColumnStretch(1, 1);
    auto* hint = new QLabel(tr("같은 시드와 규칙이면 무작위 조합과 실행 순서가 항상 같게 재현됩니다. "
                               "자기 자신과의 비교(같은 영상)는 규칙과 무관하게 제외됩니다."),
                            this);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    grid->addWidget(hint, row++, 0, 1, 4);
    left->addWidget(rulesCard);

    // ---- 계획 파일
    auto* fileCard = new Card(tr("시험 계획 파일"), this);
    fileCard->setDescription(tr("같은 시험을 그대로 다시 하거나, 목록에 적은 쌍만 평가할 때 씁니다."));
    auto* fileLayout = new QVBoxLayout(fileCard->body());
    fileLayout->setContentsMargins(0, 0, 0, 0);
    auto* buttons = new QHBoxLayout;
    m_save = new QPushButton(Icons::make(Icons::Kind::Save), tr("계획 저장…"), this);
    m_load = new QPushButton(Icons::make(Icons::Kind::Load), tr("계획 · 비교쌍 목록 불러오기…"), this);
    m_useRules = new QPushButton(tr("규칙으로 되돌리기"), this);
    buttons->addWidget(m_save);
    buttons->addWidget(m_load);
    buttons->addWidget(m_useRules);
    buttons->addStretch(1);
    fileLayout->addLayout(buttons);
    m_source = new StatusLabel(this);
    fileLayout->addWidget(m_source);
    auto* fileHint = new QLabel(tr("저장한 계획은 실행 순서까지 그대로 재현됩니다. "
                                   "'등록 영상,인식 영상' 형식의 비교쌍 목록은 위의 시드로 실행 순서를 섞어서 평가합니다."),
                                this);
    fileHint->setObjectName("hint");
    fileHint->setWordWrap(true);
    fileLayout->addWidget(fileHint);
    left->addWidget(fileCard);

    // ---- 실행 순번 범위로 부분 평가
    auto* partialCard = new Card(tr("부분 평가 (실행 순번 범위)"), this);
    partialCard->setDescription(tr("전체 비교 중 일부 순번만 실행합니다. 큰 시험을 나눠 돌리거나 빨리 시험해 볼 때 씁니다."));
    auto* partialLayout = new QHBoxLayout(partialCard->body());
    partialLayout->setContentsMargins(0, 0, 0, 0);
    m_partial = new QCheckBox(tr("비교 순번"), this);
    m_partialFirst = new QSpinBox(this);
    m_partialLast = new QSpinBox(this);
    for (QSpinBox* box : {m_partialFirst, m_partialLast}) {
        box->setRange(1, 1);
        box->setGroupSeparatorShown(true);
        box->setEnabled(false);
    }
    m_partialInfo = new QLabel(this);
    m_partialInfo->setObjectName("hint");
    partialLayout->addWidget(m_partial);
    partialLayout->addWidget(m_partialFirst);
    partialLayout->addWidget(new QLabel("~", this));
    partialLayout->addWidget(m_partialLast);
    partialLayout->addWidget(m_partialInfo, 1);
    partialCard->setLast(true);
    left->addWidget(partialCard);
    left->addStretch(1);
    outer->addLayout(left, 3);

    // ---- 계획 미리보기
    auto* previewCard = new Card(tr("시험 계획"), this);
    previewCard->setDescription(tr("이 규칙으로 실제로 실행될 비교 목록입니다 (실행 순서대로). 규칙을 바꾸면 바로 다시 만들어집니다."));
    auto* previewLayout = new QVBoxLayout(previewCard->body());
    previewLayout->setContentsMargins(0, 0, 0, 0);
    m_summary = new QLabel(this);
    m_summary->setObjectName("summary");
    m_summary->setWordWrap(true);
    m_preview = new QTableWidget(0, 4, this);
    m_preview->setHorizontalHeaderLabels({tr("순서"), tr("구분"), tr("등록 영상"), tr("인식 영상")});
    m_preview->verticalHeader()->hide();
    m_preview->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_preview->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_preview->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_preview->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_preview->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_preview->verticalHeader()->setDefaultSectionSize(28);
    m_preview->setAlternatingRowColors(true);
    previewLayout->addWidget(m_summary);
    previewLayout->addWidget(m_preview, 1);
    previewCard->setLast(true);
    outer->addWidget(previewCard, 2);

    // ---- 시그널 연결
    connect(m_preset, &QComboBox::activated, this, &RulesPage::applyPreset);
    for (QComboBox* box : {m_enroll, m_genuine, m_impostor}) connect(box, &QComboBox::currentIndexChanged, this, &RulesPage::rulesFromControls);
    for (QSpinBox* box : {m_enrollK, m_genuineK, m_impostorIndex, m_impostorK})
        connect(box, &QSpinBox::valueChanged, this, &RulesPage::rulesFromControls);
    for (QCheckBox* box : {m_symmetric, m_shuffle}) connect(box, &QCheckBox::toggled, this, &RulesPage::rulesFromControls);
    connect(m_enrollIndices, &QLineEdit::editingFinished, this, &RulesPage::rulesFromControls);
    connect(m_seed, &QLineEdit::editingFinished, this, &RulesPage::rulesFromControls);
    connect(m_newSeed, &QPushButton::clicked, this, [this] {
        m_seed->setText(QString::number(QRandomGenerator::global()->bounded(1000000000u)));
        rulesFromControls();
    });
    connect(m_save, &QPushButton::clicked, this, &RulesPage::savePlan);
    connect(m_load, &QPushButton::clicked, this, &RulesPage::loadPlan);
    connect(m_useRules, &QPushButton::clicked, m_state, &AppState::useRulePlan);
    connect(m_partial, &QCheckBox::toggled, this, &RulesPage::applyPartial);
    connect(m_partialFirst, &QSpinBox::editingFinished, this, &RulesPage::applyPartial);
    connect(m_partialLast, &QSpinBox::editingFinished, this, &RulesPage::applyPartial);
    connect(m_state, &AppState::planChanged, this, &RulesPage::refreshPlan);

    controlsFromRules();
    m_preset->setCurrentIndex(0);
    refreshPlan();
}

void RulesPage::applyPreset(int index) {
    if (index >= kCustomPreset) return;  // 사용자 정의: 지금 값을 그대로 둔다
    fpe::PlanRules rules = fpe::PlanRules::preset(kPresets[index]);
    rules.seed = m_state->rules().seed;  // seed는 유지
    m_state->setRules(rules);
    controlsFromRules();
}

void RulesPage::controlsFromRules() {
    m_updating = true;
    const fpe::PlanRules& r = m_state->rules();
    m_enroll->setCurrentIndex(static_cast<int>(r.enroll));
    QStringList indices;
    for (int i : r.enrollIndices) indices << QString::number(i);
    m_enrollIndices->setText(indices.join(","));
    m_enrollK->setValue(r.enrollRandomK);
    m_genuine->setCurrentIndex(static_cast<int>(r.genuine));
    m_genuineK->setValue(r.genuineRandomK);
    m_impostor->setCurrentIndex(static_cast<int>(r.impostor));
    m_impostorIndex->setValue(r.impostorIndex);
    m_impostorK->setValue(r.impostorRandomK);
    m_symmetric->setChecked(r.impostorSymmetric);
    m_shuffle->setChecked(r.shuffleOrder);
    m_seed->setText(QString::number(r.seed));
    m_updating = false;
    updateEnabled();
}

void RulesPage::rulesFromControls() {
    if (m_updating) return;
    fpe::PlanRules r;
    r.enroll = static_cast<fpe::PlanRules::Enroll>(m_enroll->currentIndex());
    r.enrollIndices.clear();
    for (const QString& text : m_enrollIndices->text().split(',', Qt::SkipEmptyParts)) r.enrollIndices.push_back(text.trimmed().toInt());
    r.enrollRandomK = m_enrollK->value();
    r.genuine = static_cast<fpe::PlanRules::Genuine>(m_genuine->currentIndex());
    r.genuineRandomK = m_genuineK->value();
    r.impostor = static_cast<fpe::PlanRules::Impostor>(m_impostor->currentIndex());
    r.impostorIndex = m_impostorIndex->value();
    r.impostorRandomK = m_impostorK->value();
    r.impostorSymmetric = m_symmetric->isChecked();
    r.shuffleOrder = m_shuffle->isChecked();
    r.seed = m_seed->text().toULongLong();
    m_preset->setCurrentIndex(kCustomPreset);  // 직접 고쳤으므로 "사용자 정의"
    updateEnabled();
    m_state->setRules(r);
}

void RulesPage::updateEnabled() {
    // 규칙에 필요한 칸만 보인다 (예: "지정 순번"일 때만 순번 입력). 쓰지 않는 칸이 회색으로 남아 있으면 헷갈린다.
    m_enrollIndices->setVisible(m_enroll->currentIndex() == static_cast<int>(fpe::PlanRules::Enroll::Indices));
    m_enrollK->setVisible(m_enroll->currentIndex() == static_cast<int>(fpe::PlanRules::Enroll::RandomPerSubject));
    m_genuineK->setVisible(m_genuine->currentIndex() == static_cast<int>(fpe::PlanRules::Genuine::RandomPerEnroll));
    m_impostorIndex->setVisible(m_impostor->currentIndex() == static_cast<int>(fpe::PlanRules::Impostor::SelectedIndex));
    m_impostorK->setVisible(m_impostor->currentIndex() == static_cast<int>(fpe::PlanRules::Impostor::RandomPerEnroll));
    m_seed->setEnabled(m_shuffle->isChecked() || usesRandom());
    m_newSeed->setEnabled(m_seed->isEnabled());
}

void RulesPage::applyPartial() {
    m_partialFirst->setEnabled(m_partial->isChecked());
    m_partialLast->setEnabled(m_partial->isChecked());
    if (m_partialLast->value() < m_partialFirst->value()) m_partialLast->setValue(m_partialFirst->value());
    AppState::Partial partial;
    partial.enabled = m_partial->isChecked();
    partial.first = static_cast<size_t>(m_partialFirst->value());
    partial.last = static_cast<size_t>(m_partialLast->value());
    m_state->setPartial(partial);
}

void RulesPage::savePlan() {
    const auto plan = m_state->plan();
    const auto db = m_state->database();
    if (!plan || !db) return;
    const QString file = QFileDialog::getSaveFileName(this, tr("시험 계획 저장"), m_state->folders().output + "/plan.csv", tr("CSV (*.csv)"));
    if (file.isEmpty()) return;
    try {
        fpe::PlanFile::save(*plan, *db, qpath(file));
    } catch (const fpe::EvalError& e) {
        QMessageBox::warning(this, tr("저장 실패"), uiText(e.what()));
    }
}

void RulesPage::loadPlan() {
    const QString file = QFileDialog::getOpenFileName(this, tr("계획 / 비교쌍 파일"), m_state->folders().output, tr("CSV (*.csv *.txt)"));
    if (file.isEmpty()) return;
    try {
        m_state->loadPlanFile(file);
    } catch (const fpe::EvalError& e) {
        QMessageBox::warning(this, tr("불러오기 실패"), uiText(e.what()));
    }
}

void RulesPage::refreshPlan() {
    // 파일에서 불러온 계획이면 규칙 칸을 잠근다
    const bool fromFile = !m_state->planFile().isEmpty();
    const auto plan = m_state->plan();
    const auto db = m_state->database();
    // 비교쌍 목록은 시드로 순서를 섞고, 저장한 계획은 파일의 순서·시드를 그대로 쓴다 (PlanFile::load)
    const bool pairList = fromFile && plan && plan->rulesText.rfind("pair list", 0) == 0;
    for (QWidget* w : std::initializer_list<QWidget*>{m_preset, m_enroll, m_genuine, m_impostor, m_enrollIndices, m_enrollK, m_genuineK,
                                                     m_impostorIndex, m_impostorK, m_symmetric, m_shuffle, m_seed, m_newSeed})
        w->setEnabled(!fromFile);
    if (!fromFile) updateEnabled();
    m_useRules->setVisible(fromFile);
    m_save->setEnabled(m_state->plan() != nullptr);
    if (pairList)
        m_source->show(tr("비교쌍 목록에서 불러옴: %1 (시드 %2로 실행 순서를 섞음)").arg(m_state->planFile()).arg(plan->seed), StatusLabel::Kind::Warning);
    else if (fromFile)
        m_source->show(tr("저장한 계획에서 불러옴: %1 (파일의 실행 순서 그대로)").arg(m_state->planFile()), StatusLabel::Kind::Warning);
    else m_source->show(tr("위의 규칙으로 만든 계획"), StatusLabel::Kind::Neutral);

    // 부분 평가 칸
    {
        const auto full = m_state->fullPlan();
        const size_t total = full ? full->comparisons.size() : 0;
        const QSignalBlocker block1(m_partialFirst), block2(m_partialLast), block3(m_partial);
        const int maximum = static_cast<int>(std::max<size_t>(1, total));
        const AppState::Partial& partial = m_state->partial();
        m_partialFirst->setRange(1, maximum);
        m_partialLast->setRange(1, maximum);
        m_partial->setChecked(partial.enabled);
        m_partialFirst->setValue(static_cast<int>(partial.first));
        m_partialLast->setValue(partial.last ? static_cast<int>(partial.last) : maximum);
        m_partialInfo->setText(tr("전체 %1회 중 지정 구간만 실행 (예: 10001 ~ 20000)").arg(TextFormat::count(total)));
    }

    // 요약과 미리보기 표
    m_preview->setRowCount(0);
    if (!plan || !db) {
        m_summary->setText(tr("테스트 DB를 선택하면 시험 계획이 만들어집니다."));
        return;
    }
    const QString warning = Theme::hex(Theme::Role::Warning);
    QString order;
    if (pairList || (!fromFile && m_state->rules().shuffleOrder)) order = tr("무작위 (시드 %1)").arg(plan->seed);
    else if (fromFile) order = tr("저장한 계획의 순서 (시드 %1)").arg(plan->seed);
    else order = tr("규칙 순서 그대로 (섞지 않음)");
    QString extra;
    if (m_state->partial().enabled)
        extra += tr("<br><span style='color:%3'>부분 평가: %1 ~ %2번 비교만 실행</span>")
                     .arg(TextFormat::count(m_state->partial().first), TextFormat::count(m_state->partial().last), warning);
    if (plan->excludedIdentical)
        extra += tr("<br><span style='color:%2'>내용이 같은 영상끼리의 비교 %1건 제외</span>").arg(TextFormat::count(plan->excludedIdentical), warning);
    m_summary->setText(tr("<b>등록</b> %1 · <b>인식</b> %2 템플릿<br><b>본인 비교</b> %3 · <b>타인 비교</b> %4 · <b>총</b> %5회<br><b>실행 순서</b> %6%7")
                           .arg(TextFormat::count(plan->enrollSamples.size()), TextFormat::count(plan->probeSamples.size()),
                                TextFormat::count(plan->genuineCount()), TextFormat::count(plan->impostorCount()),
                                TextFormat::count(plan->comparisons.size()), order.toHtmlEscaped(), extra));
    const int rows = static_cast<int>(std::min<size_t>(plan->comparisons.size(), kPreviewRows));
    m_preview->setRowCount(rows);
    for (int i = 0; i < rows; ++i) {
        const fpe::Comparison& c = plan->comparisons[i];
        m_preview->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
        auto* kind = new QTableWidgetItem(c.genuine ? tr("본인") : tr("타인"));
        kind->setForeground(Theme::color(c.genuine ? Theme::Role::Genuine : Theme::Role::Impostor));
        m_preview->setItem(i, 1, kind);
        m_preview->setItem(i, 2, new QTableWidgetItem(qs(db->sample(c.enroll).id)));
        m_preview->setItem(i, 3, new QTableWidgetItem(qs(db->sample(c.probe).id)));
    }
}

// 규칙 중에 무작위로 고르는 것이 있는지 (있으면 실행 순서를 섞지 않아도 시드가 쓰인다)
bool RulesPage::usesRandom() const {
    return m_enroll->currentIndex() == static_cast<int>(fpe::PlanRules::Enroll::RandomPerSubject) ||
           m_genuine->currentIndex() == static_cast<int>(fpe::PlanRules::Genuine::RandomPerEnroll) ||
           m_impostor->currentIndex() == static_cast<int>(fpe::PlanRules::Impostor::RandomPerEnroll);
}

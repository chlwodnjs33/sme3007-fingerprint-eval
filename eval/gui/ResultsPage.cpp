#include "ResultsPage.h"

#include <QApplication>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QUrl>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <cmath>
#include <optional>

#include "Card.h"
#include "eval/StatusCounts.h"
#include "eval/TextMarkup.h"
#include "Icons.h"
#include "MetricOptionsBox.h"
#include "TextFormat.h"
#include "Theme.h"
#include "eval/Chart.h"
#include "eval/Errors.h"
#include "eval/ReportBuilder.h"

ResultsPage::ResultsPage(AppState* state, QWidget* parent) : StepPage(parent), m_state(state) {
    m_loadButton = new QPushButton(Icons::make(Icons::Kind::Load), tr("이전 결과 불러오기…"), this);
    m_openButton = new QPushButton(Icons::make(Icons::Kind::Folder), tr("결과 폴더 열기"), this);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    m_stack = new QStackedWidget(this);
    outer->addWidget(m_stack);

    // ---- 결과가 없을 때: 무엇을 하면 되는지
    auto* emptyPage = new QWidget(this);
    auto* emptyLayout = new QVBoxLayout(emptyPage);
    emptyLayout->setContentsMargins(0, Theme::space(Theme::Space::XL), 0, 0);
    m_empty = new EmptyState(tr("아직 평가 결과가 없습니다"),
                             tr("3단계 실행에서 평가를 시작하거나, 지난 평가의 결과 폴더(run_…)를 불러오세요."), this);
    QPushButton* goRun = m_empty->addButton(tr("실행으로 가기"), true);
    QPushButton* loadFromEmpty = m_empty->addButton(tr("이전 결과 불러오기…"));
    emptyLayout->addWidget(m_empty, 1);
    m_stack->addWidget(emptyPage);

    auto* content = new QWidget(this);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, Theme::space(Theme::Space::L), 0, 0);
    contentLayout->setSpacing(Theme::space(Theme::Space::M));
    m_stack->addWidget(content);

    // ---- 어떤 평가의 결과인지 (알고리즘, DB, 비교 수, 시드, 결과 폴더)
    m_meta = new QLabel(this);
    m_meta->setObjectName("hint");
    m_meta->setTextInteractionFlags(Qt::TextSelectableByMouse);
    contentLayout->addWidget(m_meta);

    // ---- 판정 요약 띠: 한눈에 보는 핵심 지표. EER과 판정을 맨 앞에 둔다
    auto* strip = new QFrame(this);
    strip->setObjectName("summaryStrip");
    auto* tiles = new QHBoxLayout(strip);
    tiles->setContentsMargins(0, 0, 0, 0);
    tiles->setSpacing(0);
    m_eerTile = new MetricTile(tr("EER · 동일 오류율"), this);
    m_verdictTile = new MetricTile(tr("K-NBTC 판정"), this);
    m_fmr100Tile = new MetricTile(tr("FMR100"), this);
    m_fmr1000Tile = new MetricTile(tr("FMR1000"), this);
    m_failureTile = new MetricTile(tr("FTE · FTA"), this);
    m_errorTile = new MetricTile(tr("호출 오류"), this);
    bool first = true;
    for (MetricTile* tile : {m_eerTile, m_verdictTile, m_fmr100Tile, m_fmr1000Tile, m_failureTile, m_errorTile}) {
        tile->setFirst(first);
        first = false;
        tiles->addWidget(tile, 1);
    }
    tiles->setStretch(0, 5);  // EER 칸은 넓게 (값이 크다)
    tiles->setStretch(1, 4);
    tiles->setStretch(2, 4);
    tiles->setStretch(3, 4);
    tiles->setStretch(4, 4);
    tiles->setStretch(5, 5);  // 오류 요약은 글이 길다
    contentLayout->addWidget(strip);
    // 지표의 뜻: 칸에 마우스를 올리면 보인다 (발표 때 질문에 바로 답할 수 있게)
    m_eerTile->setToolTip(tr("EER (동일 오류율): 본인을 거부하는 비율(FNMR)과 타인을 받아들이는 비율(FMR)이 같아지는 지점의 값. "
                             "낮을수록 정확한 알고리즘입니다."));
    m_fmr100Tile->setToolTip(tr("FMR100: 타인 수락률(FMR)을 1% 이하로 맞췄을 때의 본인 거부율(FNMR). 낮을수록 좋습니다."));
    m_fmr1000Tile->setToolTip(tr("FMR1000: 타인 수락률(FMR)을 0.1% 이하로 맞췄을 때의 본인 거부율(FNMR). "
                                 "타인 비교가 1,000회 이상이어야 의미가 있습니다."));
    m_failureTile->setToolTip(tr("FTE: 등록 템플릿을 만들지 못한 비율.  FTA: 인식 템플릿을 만들지 못한 비율.\n"
                                 "K-NBTC 기준으로 둘 다 5% 미만이어야 시험 결과가 유효합니다."));
    m_errorTile->setToolTip(tr("알고리즘 함수를 부르다가 시간 초과 · 충돌 · 실패 반환 · 출력 불일치가 난 횟수. 자세한 내용은 \"오류 목록\" 탭."));
    m_verdictTile->setToolTip(tr("K-NBTC 지문 인증 기준(EER ≤ 1%, FTE · FTA < 5%)과 비교한 판정."));

    auto* body = new QHBoxLayout;
    body->setSpacing(Theme::space(Theme::Space::XL));

    // ---- 성능 지표 (명세: 특정 항목은 적용 수식 선택)
    auto* metricsCard = new Card(tr("성능 지표"), this);
    metricsCard->setDescription(tr("명세의 모든 지표와 K-NBTC 기준 판정. 계산 방법을 바꾸면 표와 위쪽 띠가 바로 다시 계산됩니다."));
    metricsCard->setLast(true);
    auto* metricsLayout = new QVBoxLayout(metricsCard->body());
    metricsLayout->setContentsMargins(0, 0, 0, 0);
    metricsLayout->addWidget(new MetricOptionsBox(m_state, this));  // 리포트 화면의 상자와 같은 값
    m_metricsTable = new QTableWidget(0, 4, this);
    m_metricsTable->setHorizontalHeaderLabels({tr("항목"), tr("결과"), tr("판정"), tr("비고")});
    m_metricsTable->verticalHeader()->hide();
    m_metricsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_metricsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_metricsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_metricsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_metricsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_metricsTable->setShowGrid(false);
    m_metricsTable->setAlternatingRowColors(false);
    m_metricsTable->setWordWrap(false);
    m_metricsTable->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_metricsTable->verticalHeader()->setDefaultSectionSize(28);
    metricsLayout->addWidget(m_metricsTable, 1);
    body->addWidget(metricsCard, 6);

    // ---- 그래프와 오류 목록 탭
    m_tabs = new QTabWidget(this);
    m_det = new ChartView(this);
    m_distribution = new ChartView(this);
    m_errorRates = new ChartView(this);
    m_roc = new ChartView(this);
    m_tabs->addTab(m_det, tr("DET 곡선"));
    m_tabs->addTab(m_distribution, tr("점수 분포"));
    m_tabs->addTab(m_errorRates, tr("FMR / FNMR"));
    m_tabs->addTab(m_roc, tr("ROC"));
    m_tabs->setTabToolTip(0, tr("임계값을 바꿀 때 FMR과 FNMR이 어떻게 맞바뀌는지. 곡선이 왼쪽 아래에 가까울수록 정확합니다."));
    m_tabs->setTabToolTip(1, tr("본인 비교(파랑)와 타인 비교(주황) 점수의 분포. 두 산이 멀리 떨어질수록 구분을 잘합니다."));
    m_tabs->setTabToolTip(2, tr("임계값 t에 따른 FMR(실선)과 FNMR(점선). 두 선이 만나는 곳이 EER입니다."));
    m_tabs->setTabToolTip(3, tr("타인 수락률(FMR)에 따른 본인 수락률(1 - FNMR). 위쪽에 붙을수록 좋습니다."));
    auto* failurePage = new QWidget(this);
    auto* failureLayout = new QVBoxLayout(failurePage);
    failureLayout->setContentsMargins(6, 6, 6, 6);
    m_failureFilter = new QComboBox(this);
    m_failureFilter->addItem(tr("모든 오류"), -1);  // 항목 데이터 = 상태 번호 (화면 글자는 한국어)
    for (fpe::CallStatus status : {fpe::CallStatus::Fail, fpe::CallStatus::Timeout, fpe::CallStatus::Crash, fpe::CallStatus::Mismatch,
                                   fpe::CallStatus::ReadError, fpe::CallStatus::HostError})
        m_failureFilter->addItem(QString::fromUtf8(fpe::toKorean(status)), static_cast<int>(status));
    m_failures = new QTableWidget(0, 7, this);
    m_failures->setHorizontalHeaderLabels({tr("함수"), tr("대상"), tr("상태"), tr("반환값"), tr("오류 코드"), tr("알고리즘 메시지"), tr("판단 근거")});
    m_failures->verticalHeader()->hide();
    m_failures->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_failures->setWordWrap(false);
    m_failures->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);  // 긴 메시지가 있어도 앞 열이 밀리지 않게
    m_failures->horizontalHeader()->setStretchLastSection(true);
    for (auto [column, width] : {std::pair{0, 104}, {1, 190}, {2, 96}, {3, 60}, {4, 70}, {5, 150}}) m_failures->setColumnWidth(column, width);
    m_failures->setAlternatingRowColors(true);
    failureLayout->addWidget(m_failureFilter);
    failureLayout->addWidget(m_failures, 1);
    m_tabs->addTab(failurePage, tr("오류 목록"));
    m_tabs->setTabToolTip(4, tr("실패하거나 이상하게 동작한 호출 하나하나와 그렇게 판단한 근거"));
    body->addWidget(m_tabs, 7);  // 그래프가 작으면 눈금 글자를 읽기 어렵다
    contentLayout->addLayout(body, 1);

    connect(m_failureFilter, &QComboBox::currentIndexChanged, this, &ResultsPage::refreshFailures);
    connect(m_loadButton, &QPushButton::clicked, this, &ResultsPage::loadPreviousRun);
    connect(loadFromEmpty, &QPushButton::clicked, this, &ResultsPage::loadPreviousRun);
    connect(goRun, &QPushButton::clicked, this, &ResultsPage::runRequested);
    connect(m_openButton, &QPushButton::clicked, this, [this] {
        if (m_state->result().valid()) QDesktopServices::openUrl(QUrl::fromLocalFile(pathq(m_state->result().run->runDir)));
    });
    connect(m_state, &AppState::metricsChanged, this, &ResultsPage::refreshMetrics);
    connect(m_state, &AppState::resultChanged, this, &ResultsPage::refreshFailures);
    refreshMetrics();
}

void ResultsPage::loadPreviousRun() {
    const QString dir = QFileDialog::getExistingDirectory(this, tr("평가 결과 폴더 (run_…) 선택"), m_state->folders().output);
    if (dir.isEmpty()) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        m_state->loadRunFolder(dir);
        QApplication::restoreOverrideCursor();
    } catch (const fpe::EvalError& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, tr("불러오기 실패"), uiText(e.what()));
    }
}

void ResultsPage::refreshMetrics() {
    m_metricsTable->setRowCount(0);
    const AppState::Result& result = m_state->result();
    m_openButton->setEnabled(result.valid());
    m_stack->setCurrentIndex(result.valid() ? 1 : 0);
    if (!result.valid()) return;
    const fpe::RunResult& run = *result.run;
    const fpe::Metrics& m = m_state->metrics();
    using Tone = MetricTile::Tone;

    m_meta->setText(tr("<b style='color:%7'>%1</b>%8 · DB %2 · 비교 %3회 (본인 %4 / 타인 %5) · 시드 %6 · ")
                        .arg(pathq(run.config.dll.filename()), pathq(result.db->root().filename()), TextFormat::count(m.nG + m.nI),
                             TextFormat::count(m.nG), TextFormat::count(m.nI))
                        .arg(result.plan->seed)
                        .arg(Theme::hex(Theme::Role::Text), run.cancelled ? tr(" (중단된 평가 — 완료분 집계)") : QString()) +
                    pathq(run.runDir.filename()));

    const bool fvc = m_state->metricOptions().eerMethod == fpe::MetricOptions::EerMethod::FvcEstimate;
    m_eerTile->setValue(TextFormat::percent(m.eer.eer),
                        (fvc ? tr("FVC 추정") : tr("교차점 보간")) +
                            (std::isnan(m.eer.low) ? QString() : tr(" · [%1, %2]").arg(TextFormat::percent(m.eer.low), TextFormat::percent(m.eer.high))),
                        Tone::Accent);
    auto operatingNote = [](const fpe::OperatingPoint& p) {
        return p.defined() ? tr("임계값 %1").arg(p.threshold, 0, 'f', 3) : tr("도달 불가");
    };
    m_fmr100Tile->setValue(TextFormat::percent(m.fmr100.value), operatingNote(m.fmr100));
    // FMR1000은 타인 비교가 1000회 이상이어야 의미가 있다
    m_fmr1000Tile->setValue(TextFormat::percent(m.fmr1000.value),
                            m.nI < 1000 ? tr("타인 비교 %1회 (1,000회 미만)").arg(TextFormat::count(m.nI)) : operatingNote(m.fmr1000),
                            m.nI < 1000 ? Tone::Warning : Tone::Normal);
    const bool validTest = m.fte < 0.05 && m.fta < 0.05;
    m_failureTile->setValue(QString("%1 · %2").arg(TextFormat::percent(m.fte, 2), TextFormat::percent(m.fta, 2)),
                            validTest ? tr("5 % 미만 · 시험 유효") : tr("5 % 이상 · 시험 무효"), validTest ? Tone::Ok : Tone::Error);
    const fpe::StatusCounts errors = fpe::StatusCounts::from(*result.plan, run);
    // 값 = 평가 프로그램이 개입한 호출 수, 설명 = 성공이 아닌 상태 전체 (없으면 판정한 호출 수)
    const bool clean = errors.calls() == errors.total(fpe::CallStatus::Ok);
    m_errorTile->setValue(errors.problems() ? TextFormat::count(errors.problems()) + tr("건") : tr("없음"),
                          clean ? tr("호출 %1회 모두 성공").arg(TextFormat::count(errors.calls())) : qs(errors.describe()),
                          errors.problems() ? Tone::Error : clean ? Tone::Ok : Tone::Warning);
    const bool pass = !std::isnan(m.eer.eer) && m.eer.eer <= 0.01;
    m_verdictTile->setValue(!validTest ? tr("결과 무효") : pass ? tr("통과") : tr("미달"),
                            !validTest ? tr("FTE · FTA 5 % 이상") : tr("기준 EER ≤ 1 %"), !validTest ? Tone::Error : pass ? Tone::Ok : Tone::Error);

    // 리포트와 같은 결과 표를 쓴다 (첫 행은 머리글이라 건너뛴다)
    const fpe::Table rows = fpe::ReportBuilder(*result.db, *result.plan, run, m).resultTable();
    // 판정 칸: K-NBTC 기준이 있는 항목만 (통과 ✓ / 미달 × / 표본 부족 !). 색과 기호를 함께 쓴다.
    struct Judgement {
        QString text;
        Theme::Role role;
        QString criterion;
    };
    auto judge = [&](const QString& item) -> std::optional<Judgement> {
        auto ratio = [](double v, double limit, const QString& rule) {
            return v < limit ? Judgement{tr("✓ 통과"), Theme::Role::Ok, rule} : Judgement{tr("× 무효"), Theme::Role::Error, rule};
        };
        if (item == "FTE") return ratio(m.fte, 0.05, tr("기준 < 5 % (넘으면 시험 무효)"));
        if (item == "FTA") return ratio(m.fta, 0.05, tr("기준 < 5 % (넘으면 시험 무효)"));
        if (item == "EER" && !std::isnan(m.eer.eer))
            return m.eer.eer <= 0.01 ? Judgement{tr("✓ 통과"), Theme::Role::Ok, tr("기준 EER ≤ 1 %")}
                                     : Judgement{tr("× 미달"), Theme::Role::Error, tr("기준 EER ≤ 1 %")};
        if (item == "FMR1000" && m.nI < 1000) return Judgement{tr("! 표본 부족"), Theme::Role::Warning, tr("타인 비교 1,000회 이상 필요")};
        return std::nullopt;
    };
    m_metricsTable->setRowCount(static_cast<int>(rows.size()) - 1);
    for (size_t i = 1; i < rows.size(); ++i) {
        const int row = static_cast<int>(i) - 1;
        for (int c = 0; c < 3; ++c) {
            const QString text = qs(fpe::TextMarkup::toPlain(rows[i][c]));  // 리포트의 아래첨자 표기 N_{G,MF} → N_G,MF
            auto* item = new QTableWidgetItem(text);
            item->setToolTip(text);
            if (c == 1) {
                QFont font = item->font();
                font.setBold(true);
                item->setFont(font);
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            }
            m_metricsTable->setItem(row, c == 2 ? 3 : c, item);  // 엔진 표의 "비고"는 4번째 칸으로
        }
        auto* verdict = new QTableWidgetItem;
        if (const auto j = judge(qs(rows[i][0]))) {
            verdict->setText(j->text);
            verdict->setForeground(Theme::color(j->role));
            verdict->setToolTip(j->criterion);
            QFont font = verdict->font();
            font.setBold(true);
            verdict->setFont(font);
        }
        m_metricsTable->setItem(row, 2, verdict);
    }

    fpe::ChartStyle style;
    style.subtitle = fpe::toUtf8(result.db->root().filename());
    auto svg = [&](fpe::ChartKind kind) { return QByteArray::fromStdString(fpe::Chart::create(kind, m, style)->toSvg()); };
    m_det->setSvg(svg(fpe::ChartKind::Det));
    m_distribution->setSvg(svg(fpe::ChartKind::ScoreDistribution));
    m_errorRates->setSvg(svg(fpe::ChartKind::ErrorRates));
    m_roc->setSvg(svg(fpe::ChartKind::Roc));
}

void ResultsPage::refreshFailures() {
    m_failures->setRowCount(0);
    const AppState::Result& result = m_state->result();
    if (!result.valid()) return;
    const fpe::RunResult& run = *result.run;
    const fpe::Plan& plan = *result.plan;
    const fpe::Database& db = *result.db;
    const int filter = m_failureFilter->currentData().toInt();  // -1 = 모든 오류

    std::vector<QStringList> rows;
    std::vector<fpe::CallStatus> statuses;  // 행마다 상태 (글자색)
    auto add = [&](const QString& function, const QString& target, const fpe::CallRecord& r) {
        if (!r.done || r.ok() || r.status == fpe::CallStatus::Skipped) return;
        if (filter >= 0 && static_cast<int>(r.status) != filter) return;
        rows.push_back({function, target, QString::fromUtf8(fpe::toKorean(r.status)), QString::number(r.ret), QString::number(r.errorCode),
                        qs(r.message), uiText(r.detail)});
        statuses.push_back(r.status);
    };
    for (int s : plan.enrollSamples) add("KISA_Enroll", qs(db.sample(s).id), run.enrolls[s]);
    for (int s : plan.probeSamples) add("KISA_Attempt", qs(db.sample(s).id), run.attempts[s]);
    for (size_t i = 0; i < run.compares.size() && rows.size() < 20000; ++i) {
        const fpe::Comparison& c = plan.comparisons[i];
        add("KISA_Compare", qs(db.sample(c.enroll).id) + " vs " + qs(db.sample(c.probe).id) + (c.genuine ? " (G)" : " (I)"), run.compares[i]);
    }

    m_failures->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        for (int c = 0; c < 7; ++c) {
            auto* item = new QTableWidgetItem(rows[i][c]);
            if (c == 2) {  // 알고리즘이 실패를 알린 것(실패 반환, 영상 읽기 실패)은 주의, 평가 프로그램이 개입한 것은 오류 색
                const fpe::CallStatus status = statuses[i];
                const bool soft = status == fpe::CallStatus::Fail || status == fpe::CallStatus::ReadError;
                item->setText((soft ? "! " : "× ") + item->text());  // 색만으로 구분하지 않도록 기호를 붙인다
                item->setForeground(Theme::color(soft ? Theme::Role::Warning : Theme::Role::Error));
                item->setToolTip(tr("로그 코드: %1").arg(fpe::toString(status)));
            } else if (c >= 5) {
                item->setToolTip(rows[i][c]);
            }
            m_failures->setItem(i, c, item);
        }
    m_tabs->setTabText(4, rows.empty() ? tr("오류 목록") : tr("오류 목록 (%1)").arg(TextFormat::count(rows.size())));
}

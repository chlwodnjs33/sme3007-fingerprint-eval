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
#include <QVBoxLayout>
#include <cmath>

#include "eval/Chart.h"
#include "eval/Errors.h"
#include "eval/ReportBuilder.h"

ResultsPage::ResultsPage(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(14);

    auto* head = new QHBoxLayout;
    m_headline = new QLabel(tr("아직 평가 결과가 없습니다."), this);
    m_headline->setObjectName("headline");
    m_headline->setTextFormat(Qt::RichText);
    auto* loadButton = new QPushButton(tr("이전 결과 불러오기…"), this);
    auto* openButton = new QPushButton(tr("결과 폴더 열기"), this);
    head->addWidget(m_headline, 1);
    head->addWidget(loadButton);
    head->addWidget(openButton);
    outer->addLayout(head);

    auto* body = new QHBoxLayout;
    body->setSpacing(14);

    // ---- 성능 지표 (명세: 특정 항목은 적용 수식 선택)
    auto* metricsCard = new Card(tr("성능 지표"), this);
    auto* metricsLayout = new QVBoxLayout(metricsCard->body());
    metricsLayout->setContentsMargins(0, 0, 0, 0);
    auto* options = new QFormLayout;
    m_eerMethod = new QComboBox(this);
    m_eerMethod->addItem(tr("FVC 추정 (t1, t2) — 명세 수식"), static_cast<int>(fpe::MetricOptions::EerMethod::FvcEstimate));
    m_eerMethod->addItem(tr("FMR/FNMR 교차점 선형 보간"), static_cast<int>(fpe::MetricOptions::EerMethod::Interpolated));
    m_probeFailure = new QComboBox(this);
    m_probeFailure->addItem(tr("인식 템플릿 실패 → N_EF (등록 실패와 동일 취급)"),
                            static_cast<int>(fpe::MetricOptions::ProbeFailure::AsEnrollFailure));
    m_probeFailure->addItem(tr("인식 템플릿 실패 → N_MF (매칭 실패로 취급)"), static_cast<int>(fpe::MetricOptions::ProbeFailure::AsMatchFailure));
    options->addRow(tr("EER 계산"), m_eerMethod);
    options->addRow(tr("FTA 처리"), m_probeFailure);
    metricsLayout->addLayout(options);
    m_metricsTable = new QTableWidget(0, 3, this);
    m_metricsTable->setHorizontalHeaderLabels({tr("항목"), tr("결과"), tr("비고")});
    m_metricsTable->verticalHeader()->hide();
    m_metricsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_metricsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_metricsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_metricsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_metricsTable->setAlternatingRowColors(true);
    m_metricsTable->setWordWrap(false);
    m_metricsTable->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_metricsTable->verticalHeader()->setDefaultSectionSize(26);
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
    auto* failurePage = new QWidget(this);
    auto* failureLayout = new QVBoxLayout(failurePage);
    failureLayout->setContentsMargins(6, 6, 6, 6);
    m_failureFilter = new QComboBox(this);
    m_failureFilter->addItems({tr("모든 오류"), "FAIL", "TIMEOUT", "CRASH", "MISMATCH", "READ_ERROR", "HOST_ERROR"});
    m_failures = new QTableWidget(0, 7, this);
    m_failures->setHorizontalHeaderLabels({tr("함수"), tr("대상"), tr("상태"), tr("반환"), tr("오류코드"), tr("알고리즘 메시지"), tr("판단 근거")});
    m_failures->verticalHeader()->hide();
    m_failures->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_failures->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_failures->horizontalHeader()->setStretchLastSection(true);
    m_failures->setAlternatingRowColors(true);
    failureLayout->addWidget(m_failureFilter);
    failureLayout->addWidget(m_failures, 1);
    m_tabs->addTab(failurePage, tr("오류 목록"));
    body->addWidget(m_tabs, 5);
    outer->addLayout(body, 1);

    connect(m_eerMethod, &QComboBox::currentIndexChanged, this, &ResultsPage::applyOptions);
    connect(m_probeFailure, &QComboBox::currentIndexChanged, this, &ResultsPage::applyOptions);
    connect(m_failureFilter, &QComboBox::currentIndexChanged, this, &ResultsPage::refreshFailures);
    connect(loadButton, &QPushButton::clicked, this, &ResultsPage::loadPreviousRun);
    connect(openButton, &QPushButton::clicked, this, [this] {
        if (m_state->result().valid()) QDesktopServices::openUrl(QUrl::fromLocalFile(pathq(m_state->result().run->runDir)));
    });
    connect(m_state, &AppState::metricsChanged, this, &ResultsPage::refreshMetrics);
    connect(m_state, &AppState::resultChanged, this, &ResultsPage::refreshFailures);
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
        QMessageBox::warning(this, tr("불러오기 실패"), qs(e.what()));
    }
}

void ResultsPage::applyOptions() {
    fpe::MetricOptions o;
    o.eerMethod = static_cast<fpe::MetricOptions::EerMethod>(m_eerMethod->currentData().toInt());
    o.probeFailure = static_cast<fpe::MetricOptions::ProbeFailure>(m_probeFailure->currentData().toInt());
    m_state->setMetricOptions(o);
}

void ResultsPage::refreshMetrics() {
    m_metricsTable->setRowCount(0);
    const AppState::Result& result = m_state->result();
    if (!result.valid()) return;
    const fpe::RunResult& run = *result.run;
    const fpe::Metrics& m = m_state->metrics();
    auto percent = [](double v) { return std::isnan(v) ? QString("N/A") : QString::number(100 * v, 'f', 3) + " %"; };
    m_headline->setText(tr("<b>%1</b> · EER <b style='color:#1f4fa8'>%2</b> · FMR100 %3 · FTE %4 · 비교 %5회%6")
                            .arg(pathq(run.config.dll.filename()), percent(m.eer.eer), percent(m.fmr100.value), percent(m.fte))
                            .arg(m.nG + m.nI)
                            .arg(run.cancelled ? tr("  <span style='color:#b25e09'>(중단된 평가)</span>") : QString()));

    // 리포트와 같은 결과 표를 쓴다 (첫 행은 머리글이라 건너뛴다)
    const fpe::Table rows = fpe::ReportBuilder(*result.db, *result.plan, run, m).resultTable();
    m_metricsTable->setRowCount(static_cast<int>(rows.size()) - 1);
    for (size_t i = 1; i < rows.size(); ++i)
        for (int c = 0; c < 3; ++c) {
            auto* item = new QTableWidgetItem(qs(rows[i][c]));
            item->setToolTip(qs(rows[i][c]));
            if (c == 1) {
                QFont font = item->font();
                font.setBold(true);
                item->setFont(font);
            }
            m_metricsTable->setItem(static_cast<int>(i) - 1, c, item);
        }

    fpe::ChartStyle style;
    style.subtitle = fpe::toUtf8(result.db->root().filename());
    auto svg = [&](fpe::ChartKind kind) { return QByteArray::fromStdString(fpe::Chart::create(kind, m, style)->toSvg()); };
    m_det->setSvg(svg(fpe::ChartKind::Det));
    m_distribution->setSvg(svg(fpe::ChartKind::ScoreDistribution));
    m_errorRates->setSvg(svg(fpe::ChartKind::ErrorRates));
    m_roc->setSvg(svg(fpe::ChartKind::Roc));

    const QSignalBlocker block1(m_eerMethod), block2(m_probeFailure);
    m_eerMethod->setCurrentIndex(m_eerMethod->findData(static_cast<int>(m_state->metricOptions().eerMethod)));
    m_probeFailure->setCurrentIndex(m_probeFailure->findData(static_cast<int>(m_state->metricOptions().probeFailure)));
}

void ResultsPage::refreshFailures() {
    m_failures->setRowCount(0);
    const AppState::Result& result = m_state->result();
    if (!result.valid()) return;
    const fpe::RunResult& run = *result.run;
    const fpe::Plan& plan = *result.plan;
    const fpe::Database& db = *result.db;
    const QString filter = m_failureFilter->currentIndex() == 0 ? QString() : m_failureFilter->currentText();

    std::vector<QStringList> rows;
    auto add = [&](const QString& function, const QString& target, const fpe::CallRecord& r) {
        const QString status = fpe::toString(r.status);
        if (!r.done || r.ok() || r.status == fpe::CallStatus::Skipped) return;
        if (!filter.isEmpty() && status != filter) return;
        rows.push_back({function, target, status, QString::number(r.ret), QString::number(r.errorCode), qs(r.message), qs(r.detail)});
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
            if (c == 2) item->setForeground(QColor(rows[i][c] == "FAIL" ? "#b25e09" : "#c4320a"));
            m_failures->setItem(i, c, item);
        }
    m_tabs->setTabText(4, rows.empty() ? tr("오류 목록") : tr("오류 목록 (%1)").arg(rows.size()));
}

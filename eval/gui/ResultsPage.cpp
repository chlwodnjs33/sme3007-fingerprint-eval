#include "ResultsPage.h"

#include <QApplication>
#include <QDesktopServices>
#include <QFileDialog>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <cmath>

ResultsPage::ResultsPage(AppState* state, QWidget* parent) : QWidget(parent), st_(state) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(14);

    auto* head = new QHBoxLayout;
    headline_ = new QLabel(tr("아직 평가 결과가 없습니다."), this);
    headline_->setObjectName("headline");
    headline_->setTextFormat(Qt::RichText);
    auto* load = new QPushButton(tr("이전 결과 불러오기…"), this);
    auto* open = new QPushButton(tr("결과 폴더 열기"), this);
    head->addWidget(headline_, 1);
    head->addWidget(load);
    head->addWidget(open);
    outer->addLayout(head);

    auto* body = new QHBoxLayout;
    body->setSpacing(14);
    // ---- metrics
    auto* mc = new Card(tr("성능 지표"), this);
    auto* ml = new QVBoxLayout(mc->body());
    ml->setContentsMargins(0, 0, 0, 0);
    auto* of = new QFormLayout;
    eerMethod_ = new QComboBox(this);
    eerMethod_->addItem(tr("FVC 추정 (t1, t2) — 명세 수식"), static_cast<int>(fpe::MetricOptions::EerMethod::FvcEstimate));
    eerMethod_->addItem(tr("FMR/FNMR 교차점 선형 보간"), static_cast<int>(fpe::MetricOptions::EerMethod::Interpolated));
    probeFailure_ = new QComboBox(this);
    probeFailure_->addItem(tr("인식 템플릿 실패 → N_EF (등록 실패와 동일 취급)"),
                           static_cast<int>(fpe::MetricOptions::ProbeFailure::AsEnrollFailure));
    probeFailure_->addItem(tr("인식 템플릿 실패 → N_MF (매칭 실패로 취급)"), static_cast<int>(fpe::MetricOptions::ProbeFailure::AsMatchFailure));
    of->addRow(tr("EER 계산"), eerMethod_);
    of->addRow(tr("FTA 처리"), probeFailure_);
    ml->addLayout(of);
    metrics_ = new QTableWidget(0, 3, this);
    metrics_->setHorizontalHeaderLabels({tr("항목"), tr("결과"), tr("비고")});
    metrics_->verticalHeader()->hide();
    metrics_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    metrics_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    metrics_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    metrics_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    metrics_->setAlternatingRowColors(true);
    metrics_->setWordWrap(false);
    metrics_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    metrics_->verticalHeader()->setDefaultSectionSize(26);
    ml->addWidget(metrics_, 1);
    body->addWidget(mc, 6);

    // ---- charts and failures
    tabs_ = new QTabWidget(this);
    det_ = new ChartView(this);
    dist_ = new ChartView(this);
    rates_ = new ChartView(this);
    roc_ = new ChartView(this);
    tabs_->addTab(det_, tr("DET 곡선"));
    tabs_->addTab(dist_, tr("점수 분포"));
    tabs_->addTab(rates_, tr("FMR / FNMR"));
    tabs_->addTab(roc_, tr("ROC"));
    auto* fw = new QWidget(this);
    auto* fl = new QVBoxLayout(fw);
    fl->setContentsMargins(6, 6, 6, 6);
    failureFilter_ = new QComboBox(this);
    failureFilter_->addItems({tr("모든 오류"), "FAIL", "TIMEOUT", "CRASH", "MISMATCH", "READ_ERROR", "HOST_ERROR"});
    failures_ = new QTableWidget(0, 7, this);
    failures_->setHorizontalHeaderLabels({tr("함수"), tr("대상"), tr("상태"), tr("반환"), tr("오류코드"), tr("알고리즘 메시지"), tr("판단 근거")});
    failures_->verticalHeader()->hide();
    failures_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    failures_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    failures_->horizontalHeader()->setStretchLastSection(true);
    failures_->setAlternatingRowColors(true);
    fl->addWidget(failureFilter_);
    fl->addWidget(failures_, 1);
    tabs_->addTab(fw, tr("오류 목록"));
    body->addWidget(tabs_, 5);
    outer->addLayout(body, 1);

    connect(eerMethod_, &QComboBox::currentIndexChanged, this, &ResultsPage::applyOptions);
    connect(probeFailure_, &QComboBox::currentIndexChanged, this, &ResultsPage::applyOptions);
    connect(failureFilter_, &QComboBox::currentIndexChanged, this, &ResultsPage::refreshFailures);
    connect(load, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("평가 결과 폴더 (run_…) 선택"), st_->outputDir);
        if (dir.isEmpty()) return;
        QString err;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const bool ok = st_->loadRunFolder(dir, &err);
        QApplication::restoreOverrideCursor();
        if (!ok) QMessageBox::warning(this, tr("불러오기 실패"), err);
    });
    connect(open, &QPushButton::clicked, this, [this] {
        if (st_->result) QDesktopServices::openUrl(QUrl::fromLocalFile(pathq(st_->result->runDir)));
    });
    connect(st_, &AppState::metricsChanged, this, &ResultsPage::refreshMetrics);
    connect(st_, &AppState::resultChanged, this, &ResultsPage::refreshFailures);
}

void ResultsPage::applyOptions() {
    fpe::MetricOptions o;
    o.eerMethod = static_cast<fpe::MetricOptions::EerMethod>(eerMethod_->currentData().toInt());
    o.probeFailure = static_cast<fpe::MetricOptions::ProbeFailure>(probeFailure_->currentData().toInt());
    st_->setMetricOptions(o);
}

void ResultsPage::refreshMetrics() {
    metrics_->setRowCount(0);
    if (!st_->result || !st_->resultPlan) return;
    const auto& r = *st_->result;
    const auto& m = st_->metrics;
    auto pct = [](double v) { return std::isnan(v) ? QString("N/A") : QString::number(100 * v, 'f', 3) + " %"; };
    headline_->setText(tr("<b>%1</b> · EER <b style='color:#1f4fa8'>%2</b> · FMR100 %3 · FTE %4 · 비교 %5회%6")
                           .arg(pathq(r.config.dll.filename()), pct(m.eer.eer), pct(m.fmr100.value), pct(m.fte))
                           .arg(m.nG + m.nI)
                           .arg(r.cancelled ? tr("  <span style='color:#b25e09'>(중단된 평가)</span>") : QString()));
    const auto rows = fpe::resultTable(*st_->resultPlan, r, m);
    metrics_->setRowCount(static_cast<int>(rows.size()) - 1);
    for (size_t i = 1; i < rows.size(); ++i)
        for (int c = 0; c < 3; ++c) {
            auto* it = new QTableWidgetItem(qs(rows[i][c]));
            it->setToolTip(qs(rows[i][c]));
            if (c == 1) {
                QFont f = it->font();
                f.setBold(true);
                it->setFont(f);
            }
            metrics_->setItem(static_cast<int>(i) - 1, c, it);
        }

    fpe::ChartStyle cs;
    cs.subtitle = st_->resultDb ? fpe::toUtf8(st_->resultDb->root().filename()) : std::string();
    auto svg = [&](fpe::ChartKind k) { return QByteArray::fromStdString(fpe::chartSvg(k, m, cs)); };
    det_->setSvg(svg(fpe::ChartKind::Det));
    dist_->setSvg(svg(fpe::ChartKind::ScoreDistribution));
    rates_->setSvg(svg(fpe::ChartKind::ErrorRates));
    roc_->setSvg(svg(fpe::ChartKind::Roc));
    {
        const QSignalBlocker b1(eerMethod_), b2(probeFailure_);
        eerMethod_->setCurrentIndex(eerMethod_->findData(static_cast<int>(st_->metricOptions.eerMethod)));
        probeFailure_->setCurrentIndex(probeFailure_->findData(static_cast<int>(st_->metricOptions.probeFailure)));
    }
}

void ResultsPage::refreshFailures() {
    failures_->setRowCount(0);
    if (!st_->result || !st_->resultPlan || !st_->resultDb) return;
    const auto& r = *st_->result;
    const auto& plan = *st_->resultPlan;
    const auto& S = st_->resultDb->samples();
    const QString filter = failureFilter_->currentIndex() == 0 ? QString() : failureFilter_->currentText();
    std::vector<QStringList> rows;
    auto add = [&](const QString& fn, const QString& target, fpe::CallStatus s, int ret, int code, const std::string& msg,
                   const std::string& detail) {
        const QString st = fpe::toString(s);
        if (s == fpe::CallStatus::Ok || s == fpe::CallStatus::Skipped) return;
        if (!filter.isEmpty() && st != filter) return;
        rows.push_back({fn, target, st, QString::number(ret), QString::number(code), qs(msg), qs(detail)});
    };
    for (int i : plan.enrollSamples)
        if (r.enrolls[i].done) add("KISA_Enroll", qs(S[i].id), r.enrolls[i].status, r.enrolls[i].ret, r.enrolls[i].errorCode,
                                   r.enrolls[i].message, r.enrolls[i].detail);
    for (int i : plan.probeSamples)
        if (r.attempts[i].done) add("KISA_Attempt", qs(S[i].id), r.attempts[i].status, r.attempts[i].ret, r.attempts[i].errorCode,
                                    r.attempts[i].message, r.attempts[i].detail);
    for (size_t i = 0; i < r.compares.size() && rows.size() < 20000; ++i) {
        const auto& c = r.compares[i];
        if (!c.done) continue;
        const auto& pc = plan.comparisons[i];
        add("KISA_Compare", qs(S[pc.enroll].id) + " vs " + qs(S[pc.probe].id) + (pc.genuine ? " (G)" : " (I)"), c.status, c.ret,
            c.errorCode, c.message, c.detail);
    }
    failures_->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        for (int c = 0; c < 7; ++c) {
            auto* it = new QTableWidgetItem(rows[i][c]);
            if (c == 2) it->setForeground(QColor(rows[i][c] == "FAIL" ? "#b25e09" : "#c4320a"));
            failures_->setItem(i, c, it);
        }
    tabs_->setTabText(4, rows.empty() ? tr("오류 목록") : tr("오류 목록 (%1)").arg(rows.size()));
}

#include "RunPage.h"

#include <QApplication>
#include <algorithm>
#include <QDateTime>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QScrollBar>
#include <QVBoxLayout>
#include <thread>

// ------------------------------------------------------------------------------------------- thread
EvaluationThread::EvaluationThread(std::shared_ptr<const fpe::Database> db, std::shared_ptr<const fpe::Plan> plan,
                                   fpe::RunConfig cfg, QObject* parent)
    : QThread(parent), db_(std::move(db)), plan_(std::move(plan)), eval_(*db_, *plan_, std::move(cfg)) {}

void EvaluationThread::run() {
    auto r = std::make_shared<fpe::RunResult>(eval_.run(
        [this](const fpe::Progress& p) { emit progressed(p); },
        [this](const fpe::LogEvent& e) { emit logged(static_cast<int>(e.level), qs(e.text)); }));
    result_ = std::move(r);
}

// ------------------------------------------------------------------------------------------- page
RunPage::RunPage(AppState* state, QWidget* parent) : QWidget(parent), st_(state) {
    qRegisterMetaType<fpe::Progress>("fpe::Progress");
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(14);

    auto* top = new QHBoxLayout;
    top->setSpacing(14);
    // ---- settings
    auto* sc = new Card(tr("실행 설정"), this);
    auto* sf = new QFormLayout(sc->body());
    sf->setContentsMargins(0, 0, 0, 0);
    workers_ = new QSpinBox(this);
    workers_->setRange(1, 64);
    workers_->setSuffix(tr(" 개 프로세스"));
    workers_->setToolTip(tr("동시에 실행할 알고리즘 프로세스 수 (CPU 코어 %1개)").arg(std::thread::hardware_concurrency()));
    extractTimeout_ = new QSpinBox(this);
    extractTimeout_->setRange(100, 600000);
    extractTimeout_->setSingleStep(1000);
    extractTimeout_->setSuffix(" ms");
    compareTimeout_ = new QSpinBox(this);
    compareTimeout_->setRange(100, 600000);
    compareTimeout_->setSingleStep(1000);
    compareTimeout_->setSuffix(" ms");
    scorePolicy_ = new QComboBox(this);
    scorePolicy_->addItem(tr("소수 넷째 자리 이상이면 비교 거부 (K-NBTC)"), static_cast<int>(fpe::ScorePolicy::RejectExtraDecimals));
    scorePolicy_->addItem(tr("소수 셋째 자리로 반올림해 사용"), static_cast<int>(fpe::ScorePolicy::RoundTo3));
    scorePolicy_->addItem(tr("반환값 그대로 사용"), static_cast<int>(fpe::ScorePolicy::AcceptAsIs));
    saveTemplates_ = new QCheckBox(tr("알고리즘 생성물(템플릿)을 파일로 저장"), this);
    sf->addRow(tr("병렬 수행"), workers_);
    sf->addRow(tr("Enroll/Attempt 제한 시간"), extractTimeout_);
    sf->addRow(tr("Compare 제한 시간"), compareTimeout_);
    sf->addRow(tr("점수 검증"), scorePolicy_);
    sf->addRow(QString(), saveTemplates_);
    top->addWidget(sc, 3);

    // ---- control
    auto* cc = new Card(tr("실행"), this);
    auto* cl = new QVBoxLayout(cc->body());
    cl->setContentsMargins(0, 0, 0, 0);
    ready_ = new StatusLabel(this);
    auto* br = new QHBoxLayout;
    check_ = new QPushButton(tr("사전 점검"), this);
    start_ = new QPushButton(tr("▶ 평가 시작"), this);
    start_->setObjectName("primary");
    stop_ = new QPushButton(tr("■ 강제 종료"), this);
    stop_->setObjectName("danger");
    stop_->setEnabled(false);
    br->addWidget(check_);
    br->addStretch(1);
    br->addWidget(stop_);
    br->addWidget(start_);
    phase_ = new QLabel(tr("대기 중"), this);
    phase_->setObjectName("phase");
    bar_ = new QProgressBar(this);
    bar_->setRange(0, 1000);
    bar_->setValue(0);
    bar_->setTextVisible(true);
    bar_->setFormat("%p%");
    counters_ = new QLabel(this);
    counters_->setTextFormat(Qt::RichText);
    timing_ = new QLabel(this);
    timing_->setObjectName("hint");
    cl->addWidget(ready_);
    cl->addLayout(br);
    cl->addSpacing(6);
    cl->addWidget(phase_);
    cl->addWidget(bar_);
    cl->addWidget(counters_);
    cl->addWidget(timing_);
    cl->addStretch(1);
    top->addWidget(cc, 4);
    outer->addLayout(top);

    // ---- retry only the failed calls of the last evaluation
    auto* rc = new Card(tr("오류 건만 재수행 (직전 평가 결과 기준)"), this);
    auto* rl = new QHBoxLayout(rc->body());
    rl->setContentsMargins(0, 0, 0, 0);
    const std::pair<const char*, fpe::CallStatus> kinds[] = {{"TIMEOUT", fpe::CallStatus::Timeout},
                                                            {"CRASH", fpe::CallStatus::Crash},
                                                            {"HOST_ERROR", fpe::CallStatus::HostError},
                                                            {"FAIL", fpe::CallStatus::Fail},
                                                            {"MISMATCH", fpe::CallStatus::Mismatch}};
    for (const auto& [name, status] : kinds) {
        auto* b = new QCheckBox(name, this);
        b->setChecked(status == fpe::CallStatus::Timeout || status == fpe::CallStatus::Crash || status == fpe::CallStatus::HostError);
        rl->addWidget(b);
        retryStatus_.push_back({b, status});
    }
    rl->addStretch(1);
    retry_ = new QPushButton(tr("선택한 오류 재수행"), this);
    retry_->setToolTip(tr("성공한 템플릿과 비교 결과는 그대로 두고, 선택한 상태의 호출만 다시 실행해 새 결과 폴더를 만듭니다."));
    retry_->setEnabled(false);
    rl->addWidget(retry_);
    outer->addWidget(rc);

    // ---- log
    auto* lc = new Card(tr("이벤트 로그"), this);
    auto* ll = new QVBoxLayout(lc->body());
    ll->setContentsMargins(0, 0, 0, 0);
    log_ = new QPlainTextEdit(this);
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(5000);
    log_->setObjectName("log");
    ll->addWidget(log_);
    outer->addWidget(lc, 1);

    // initial values first: the change handlers below copy *all* controls into the state
    workers_->setValue(st_->workers);
    extractTimeout_->setValue(st_->extractTimeoutMs);
    compareTimeout_->setValue(st_->compareTimeoutMs);
    scorePolicy_->setCurrentIndex(scorePolicy_->findData(static_cast<int>(st_->scorePolicy)));
    saveTemplates_->setChecked(st_->saveTemplates);

    connect(check_, &QPushButton::clicked, this, [this] { preflight(true, false); });
    connect(start_, &QPushButton::clicked, this, [this] { start(true); });
    connect(stop_, &QPushButton::clicked, this, &RunPage::stop);
    connect(retry_, &QPushButton::clicked, this, &RunPage::startRetry);
    connect(st_, &AppState::resultChanged, this, [this] { retry_->setEnabled(!thread_ && st_->result && st_->result->error.empty()); });
    for (QSpinBox* s : {workers_, extractTimeout_, compareTimeout_}) connect(s, &QSpinBox::valueChanged, this, &RunPage::syncSettings);
    connect(scorePolicy_, &QComboBox::currentIndexChanged, this, &RunPage::syncSettings);
    connect(saveTemplates_, &QCheckBox::toggled, this, &RunPage::syncSettings);
    connect(st_, &AppState::setupChanged, this, &RunPage::refreshReady);
    connect(st_, &AppState::planChanged, this, &RunPage::refreshReady);

    refreshReady();
}

void RunPage::syncSettings() {
    st_->workers = workers_->value();
    st_->extractTimeoutMs = extractTimeout_->value();
    st_->compareTimeoutMs = compareTimeout_->value();
    st_->scorePolicy = static_cast<fpe::ScorePolicy>(scorePolicy_->currentData().toInt());
    st_->saveTemplates = saveTemplates_->isChecked();
}

void RunPage::refreshReady() {
    if (thread_) return;
    QString why;
    if (st_->readyToRun(&why)) {
        const auto& p = *st_->plan;
        ready_->show(tr("준비 완료: 템플릿 %1개, 비교 %2회 (본인 %3 / 타인 %4)")
                         .arg(p.enrollSamples.size() + p.probeSamples.size())
                         .arg(p.comparisons.size())
                         .arg(p.genuineCount())
                         .arg(p.impostorCount()),
                     StatusLabel::Kind::Ok);
        start_->setEnabled(true);
    } else {
        ready_->show(why, StatusLabel::Kind::Warning);
        start_->setEnabled(false);
    }
    check_->setEnabled(start_->isEnabled());
}

bool RunPage::preflight(bool interactive, bool askToContinue) {
    syncSettings();
    QString why;
    if (!st_->readyToRun(&why)) {
        if (interactive || askToContinue) QMessageBox::warning(this, tr("실행할 수 없음"), why);
        else onLog(2, why);
        return false;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auto issues = fpe::Evaluation::preflight(*st_->db, *st_->plan, st_->makeRunConfig());
    QApplication::restoreOverrideCursor();
    if (issues.empty()) {
        if (interactive) QMessageBox::information(this, tr("사전 점검"), tr("문제가 발견되지 않았습니다."));
        onLog(0, tr("사전 점검 통과"));
        return true;
    }
    QStringList l;
    for (const auto& s : issues) l << "• " + qs(s);
    for (const auto& s : issues) onLog(1, tr("사전 점검: ") + qs(s));
    if (interactive) {
        QMessageBox::warning(this, tr("사전 점검"), tr("다음 문제가 있습니다:\n\n") + l.join("\n"));
        return false;
    }
    if (!askToContinue) return true;  // unattended: problem images are counted as FTE/FTA
    return QMessageBox::question(this, tr("사전 점검"),
                                 tr("다음 문제가 있습니다:\n\n%1\n\n그래도 평가를 시작할까요? (문제 영상은 FTE/FTA로 집계됩니다)").arg(l.join("\n")),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

void RunPage::start(bool interactive) {
    if (thread_ || !preflight(false, interactive)) return;
    st_->saveSettings();
    log_->clear();
    onLog(0, tr("평가 시작"));
    auto db = std::const_pointer_cast<const fpe::Database>(st_->db);
    auto plan = std::make_shared<const fpe::Plan>(*st_->plan);  // the run keeps its own copy
    launch(new EvaluationThread(db, plan, st_->makeRunConfig(), this));
}

void RunPage::startRetry() {
    if (thread_ || !st_->result || !st_->resultDb || !st_->resultPlan) return;
    std::vector<fpe::CallStatus> statuses;
    QStringList names;
    for (const auto& [box, status] : retryStatus_)
        if (box->isChecked()) statuses.push_back(status), names << box->text();
    size_t n = 0;
    auto failed = [&](fpe::CallStatus s) { return std::find(statuses.begin(), statuses.end(), s) != statuses.end(); };
    for (const auto& r : st_->result->enrolls) n += r.done && failed(r.status);
    for (const auto& r : st_->result->attempts) n += r.done && failed(r.status);
    for (const auto& r : st_->result->compares) n += (r.done && failed(r.status)) || !r.done;
    if (n == 0) {
        QMessageBox::information(this, tr("재수행"), tr("선택한 상태(%1)의 호출이 없습니다.").arg(names.join(", ")));
        return;
    }
    if (QMessageBox::question(this, tr("오류 건 재수행"),
                              tr("직전 평가에서 %1 상태였던 호출 약 %2건(과 그 결과에 의존하는 비교)만 다시 실행합니다.\n"
                                 "나머지 결과는 그대로 가져와 새 결과 폴더를 만듭니다. 계속할까요?")
                                  .arg(names.join(", "))
                                  .arg(n)) != QMessageBox::Yes)
        return;
    syncSettings();
    fpe::RunConfig cfg = st_->result->config;  // same algorithm and sensor as the original run
    cfg.workers = st_->workers;
    cfg.extractTimeoutMs = st_->extractTimeoutMs;
    cfg.compareTimeoutMs = st_->compareTimeoutMs;
    log_->clear();
    onLog(0, tr("오류 건 재수행: %1 (%2)").arg(pathq(st_->result->runDir), names.join(", ")));
    auto t = new EvaluationThread(st_->resultDb, st_->resultPlan, cfg, this);
    t->setRetry(st_->result, statuses);
    launch(t);
}

void RunPage::launch(EvaluationThread* t) {
    thread_ = t;
    connect(thread_, &EvaluationThread::progressed, this, &RunPage::onProgress);
    connect(thread_, &EvaluationThread::logged, this, &RunPage::onLog);
    connect(thread_, &QThread::finished, this, &RunPage::onFinished);
    start_->setEnabled(false);
    check_->setEnabled(false);
    retry_->setEnabled(false);
    stop_->setEnabled(true);
    for (QWidget* w : std::initializer_list<QWidget*>{workers_, extractTimeout_, compareTimeout_, scorePolicy_, saveTemplates_}) w->setEnabled(false);
    bar_->setValue(0);
    st_->setRunning(true);
    thread_->start();
}

void RunPage::stop() {
    if (!thread_) return;
    stop_->setEnabled(false);
    onLog(1, tr("강제 종료 요청: 실행 중인 알고리즘 프로세스를 종료합니다"));
    thread_->requestStop();
}

void RunPage::onProgress(const fpe::Progress& p) {
    const char* names[] = {"준비", "템플릿 추출 (Enroll / Attempt)", "비교 (Compare)", "마무리", "완료"};
    phase_->setText(tr("%1 — %2 / %3").arg(tr(names[static_cast<int>(p.phase)])).arg(p.done).arg(p.total));
    if (p.overallTotal) bar_->setValue(static_cast<int>(1000.0 * p.overallDone / p.overallTotal));
    counters_->setText(tr("성공 <b style='color:#18794e'>%1</b> · 실패 <b>%2</b> · 시간초과 <b style='color:#b25e09'>%3</b> · "
                          "충돌 <b style='color:#c4320a'>%4</b> · 불일치 <b style='color:#c4320a'>%5</b> · 활성 프로세스 %6")
                           .arg(p.ok)
                           .arg(p.failed)
                           .arg(p.timeouts)
                           .arg(p.crashes)
                           .arg(p.mismatches)
                           .arg(p.workersAlive));
    timing_->setText(tr("경과 %1 · 남은 시간 %2 · %3 호출/초")
                         .arg(formatDuration(p.elapsedSec), formatDuration(p.etaSec))
                         .arg(p.perSecond, 0, 'f', 1));
}

void RunPage::onLog(int level, const QString& text) {
    const QString time = QDateTime::currentDateTime().toString("HH:mm:ss");
    const char* color = level == 2 ? "#c4320a" : level == 1 ? "#b25e09" : "#1d2330";
    log_->appendHtml(QString("<span style='color:#8a93a3'>%1</span> <span style='color:%2'>%3</span>").arg(time, color, text.toHtmlEscaped()));
    log_->verticalScrollBar()->setValue(log_->verticalScrollBar()->maximum());
}

void RunPage::onFinished() {
    auto r = thread_->result();
    auto db = thread_->database();
    auto plan = thread_->plan();
    thread_->deleteLater();
    thread_ = nullptr;
    stop_->setEnabled(false);
    for (QWidget* w : std::initializer_list<QWidget*>{workers_, extractTimeout_, compareTimeout_, scorePolicy_, saveTemplates_}) w->setEnabled(true);
    st_->setRunning(false);
    refreshReady();
    if (!r || !r->error.empty()) {
        phase_->setText(tr("실패"));
        const QString e = r ? qs(r->error) : tr("알 수 없는 오류");
        onLog(2, e);
        QMessageBox::critical(this, tr("평가 실패"), e);
        return;
    }
    phase_->setText(r->cancelled ? tr("중단됨 — 완료된 비교까지 집계했습니다") : tr("완료 — %1").arg(formatDuration(r->elapsedSec)));
    if (!r->cancelled) bar_->setValue(1000);
    onLog(r->cancelled ? 1 : 0, tr("결과 폴더: %1").arg(pathq(r->runDir)));
    st_->setResult(r, db, plan);
    retry_->setEnabled(true);
    emit finished();
}

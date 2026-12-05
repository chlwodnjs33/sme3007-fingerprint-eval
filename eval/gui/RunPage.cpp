#include "RunPage.h"

#include <QApplication>
#include <QDateTime>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QScrollBar>
#include <QVBoxLayout>
#include <algorithm>
#include <thread>

#include "Card.h"
#include "FieldHint.h"
#include "eval/StatusCounts.h"
#include "Icons.h"
#include "TextFormat.h"
#include "Theme.h"

RunPage::RunPage(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    qRegisterMetaType<fpe::Progress>("fpe::Progress");  // 시그널로 스레드 사이에 넘기기 위해 등록
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(14);
    auto* top = new QHBoxLayout;
    top->setSpacing(14);

    // ---- 실행 설정
    auto* settingsCard = new Card(tr("실행 설정"), this);
    settingsCard->setDescription(tr("알고리즘을 어떻게 돌릴지 정합니다. 기본값 그대로 실행해도 됩니다."));
    auto* settingsForm = new QFormLayout(settingsCard->body());
    settingsForm->setContentsMargins(0, 0, 0, 0);
    m_workers = new QSpinBox(this);
    m_workers->setRange(1, 64);
    m_workers->setSuffix(tr("개 프로세스"));
    m_workers->setToolTip(tr("동시에 실행할 알고리즘 프로세스 수 (CPU 코어 %1개)").arg(std::thread::hardware_concurrency()));
    m_extractTimeout = new QSpinBox(this);
    m_compareTimeout = new QSpinBox(this);
    for (QSpinBox* box : {m_extractTimeout, m_compareTimeout}) {
        box->setRange(100, 600000);
        box->setSingleStep(1000);
        box->setSuffix(" ms");
    }
    m_scorePolicy = new QComboBox(this);
    m_scorePolicy->addItem(tr("소수 넷째 자리 이상이면 비교 거부 (K-NBTC)"), static_cast<int>(fpe::ScorePolicy::RejectExtraDecimals));
    m_scorePolicy->addItem(tr("소수 셋째 자리로 반올림해 사용"), static_cast<int>(fpe::ScorePolicy::RoundTo3));
    m_scorePolicy->addItem(tr("반환값 그대로 사용"), static_cast<int>(fpe::ScorePolicy::AcceptAsIs));
    m_saveTemplates = new QCheckBox(tr("알고리즘 생성물(템플릿)을 파일로 저장"), this);
    settingsForm->addRow(tr("병렬 수행"), m_workers);
    settingsForm->addRow(QString(), new FieldHint(tr("알고리즘을 동시에 몇 개 띄울지. 많을수록 빨리 끝납니다 (이 PC의 CPU 코어 %1개).")
                                                      .arg(std::thread::hardware_concurrency()), this));
    m_extractTimeout->setToolTip(tr("KISA_Enroll(등록) · KISA_Attempt(인식) 한 번에 허용하는 시간. 넘으면 시간 초과로 처리하고 프로세스를 다시 띄웁니다."));
    m_compareTimeout->setToolTip(tr("KISA_Compare(비교) 한 번에 허용하는 시간"));
    settingsForm->addRow(tr("템플릿 추출 제한 시간"), m_extractTimeout);
    settingsForm->addRow(QString(), new FieldHint(tr("지문 영상 한 장에서 템플릿을 만드는 데 허용하는 시간. 넘으면 시간 초과로 기록하고 "
                                                     "알고리즘 프로세스를 새로 띄웁니다."), this));
    settingsForm->addRow(tr("비교 제한 시간"), m_compareTimeout);
    settingsForm->addRow(QString(), new FieldHint(tr("템플릿 두 개를 비교해 점수를 내는 데 허용하는 시간."), this));
    settingsForm->addRow(tr("점수 검증"), m_scorePolicy);
    settingsForm->addRow(QString(), new FieldHint(tr("규격상 점수는 0 ~ 1, 소수 셋째 자리까지입니다. 더 정밀한 점수를 어떻게 처리할지 고릅니다."), this));
    settingsForm->addRow(QString(), m_saveTemplates);
    settingsForm->addRow(QString(), new FieldHint(tr("켜면 알고리즘이 만든 템플릿을 저장 폴더에 파일로 남깁니다."), this));
    top->addWidget(settingsCard, 3);

    // ---- 실행 제어와 진행 상황
    auto* controlCard = new Card(tr("실행"), this);
    controlCard->setDescription(tr("\"사전 점검\"은 DLL · DB · 계획을 미리 확인합니다. \"평가 시작\"을 누르면 진행률과 오류 수가 실시간으로 보입니다."));
    auto* controlLayout = new QVBoxLayout(controlCard->body());
    controlLayout->setContentsMargins(0, 0, 0, 0);
    m_ready = new StatusLabel(this);
    auto* buttons = new QHBoxLayout;
    m_check = new QPushButton(Icons::make(Icons::Kind::Check), tr("사전 점검"), this);
    m_start = new QPushButton(Icons::make(Icons::Kind::Play, Theme::color(Theme::Role::Card)), tr("평가 시작"), this);
    m_start->setObjectName("primary");
    m_stop = new QPushButton(Icons::make(Icons::Kind::Stop, Theme::color(Theme::Role::Error)), tr("강제 종료"), this);
    m_stop->setObjectName("danger");
    m_stop->setEnabled(false);
    buttons->addWidget(m_check);
    buttons->addStretch(1);
    buttons->addWidget(m_stop);
    buttons->addWidget(m_start);
    m_phase = new QLabel(tr("대기 중"), this);
    m_phase->setObjectName("phase");
    m_bar = new QProgressBar(this);
    m_bar->setRange(0, 1000);
    m_bar->setValue(0);
    m_bar->setTextVisible(true);
    m_bar->setFormat("%p%");
    m_counters = new QLabel(this);
    m_counters->setTextFormat(Qt::RichText);
    m_timing = new QLabel(this);
    m_timing->setObjectName("hint");
    m_outcome = new StatusLabel(this);  // 끝난 뒤의 오류 요약 (평가 전에는 비어 있다)
    controlLayout->addWidget(m_ready);
    controlLayout->addLayout(buttons);
    controlLayout->addSpacing(6);
    controlLayout->addWidget(m_phase);
    controlLayout->addWidget(m_bar);
    controlLayout->addWidget(m_counters);
    controlLayout->addWidget(m_timing);
    controlLayout->addWidget(m_outcome);
    controlLayout->addStretch(1);
    top->addWidget(controlCard, 4);
    outer->addLayout(top);

    // ---- 직전 평가의 오류 건만 재수행
    auto* retryCard = new Card(tr("오류 건만 재수행 (직전 평가 결과 기준)"), this);
    retryCard->setDescription(tr("직전 평가에서 실패한 호출만 다시 실행합니다. 성공한 결과는 그대로 쓰고 새 결과 폴더를 만듭니다."));
    auto* retryLayout = new QHBoxLayout(retryCard->body());
    retryLayout->setContentsMargins(0, 0, 0, 0);
    for (fpe::CallStatus status : {fpe::CallStatus::Timeout, fpe::CallStatus::Crash, fpe::CallStatus::HostError, fpe::CallStatus::Fail,
                                   fpe::CallStatus::Mismatch}) {
        auto* box = new QCheckBox(QString::fromUtf8(fpe::toKorean(status)), this);
        box->setToolTip(tr("로그 코드: %1").arg(fpe::toString(status)));
        box->setChecked(status == fpe::CallStatus::Timeout || status == fpe::CallStatus::Crash || status == fpe::CallStatus::HostError);
        retryLayout->addWidget(box);
        m_retryStatuses.push_back({box, status});
    }
    retryLayout->addStretch(1);
    m_retry = new QPushButton(Icons::make(Icons::Kind::Retry), tr("선택한 오류 재수행"), this);
    m_retry->setToolTip(tr("성공한 템플릿과 비교 결과는 그대로 두고, 선택한 상태의 호출만 다시 실행해 새 결과 폴더를 만듭니다."));
    m_retry->setEnabled(false);
    retryLayout->addWidget(m_retry);
    outer->addWidget(retryCard);

    // ---- 이벤트 로그
    auto* logCard = new Card(tr("이벤트 로그"), this);
    logCard->setDescription(tr("실행 중에 일어난 일(시작, 프로세스 재시작, 오류)이 시간 순서로 기록됩니다. 파일로도 logs\\events.log에 남습니다."));
    auto* logLayout = new QVBoxLayout(logCard->body());
    logLayout->setContentsMargins(0, 0, 0, 0);
    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(5000);
    m_log->setObjectName("log");
    m_log->setPlaceholderText(tr("평가를 시작하면 여기에 진행 상황이 기록됩니다."));
    logLayout->addWidget(m_log);
    outer->addWidget(logCard, 1);

    // 초깃값을 먼저 넣는다: 아래의 변경 시그널은 화면의 모든 설정 값을 AppState로 복사하기 때문
    const AppState::RunSettings& settings = m_state->runSettings();
    m_workers->setValue(settings.workers);
    m_extractTimeout->setValue(settings.extractTimeoutMs);
    m_compareTimeout->setValue(settings.compareTimeoutMs);
    m_scorePolicy->setCurrentIndex(m_scorePolicy->findData(static_cast<int>(settings.scorePolicy)));
    m_saveTemplates->setChecked(settings.saveTemplates);

    connect(m_check, &QPushButton::clicked, this, [this] { preflight(true, false); });
    connect(m_start, &QPushButton::clicked, this, [this] { start(true); });
    connect(m_stop, &QPushButton::clicked, this, &RunPage::stop);
    connect(m_retry, &QPushButton::clicked, this, &RunPage::startRetry);
    connect(m_state, &AppState::resultChanged, this, [this] { m_retry->setEnabled(!m_thread && m_state->result().valid()); });
    for (QSpinBox* box : {m_workers, m_extractTimeout, m_compareTimeout}) connect(box, &QSpinBox::valueChanged, this, &RunPage::saveSettings);
    connect(m_scorePolicy, &QComboBox::currentIndexChanged, this, &RunPage::saveSettings);
    connect(m_saveTemplates, &QCheckBox::toggled, this, &RunPage::saveSettings);
    connect(m_state, &AppState::setupChanged, this, &RunPage::refreshReady);
    connect(m_state, &AppState::planChanged, this, &RunPage::refreshReady);
    refreshReady();
}

void RunPage::saveSettings() {
    AppState::RunSettings s;
    s.workers = m_workers->value();
    s.extractTimeoutMs = m_extractTimeout->value();
    s.compareTimeoutMs = m_compareTimeout->value();
    s.scorePolicy = static_cast<fpe::ScorePolicy>(m_scorePolicy->currentData().toInt());
    s.saveTemplates = m_saveTemplates->isChecked();
    m_state->setRunSettings(s);
}

void RunPage::setSettingsEnabled(bool enabled) {
    for (QWidget* w : std::initializer_list<QWidget*>{m_workers, m_extractTimeout, m_compareTimeout, m_scorePolicy, m_saveTemplates})
        w->setEnabled(enabled);
}

void RunPage::refreshReady() {
    if (m_thread) return;
    QString why;
    if (m_state->readyToRun(&why)) {
        const fpe::Plan& p = *m_state->plan();
        m_ready->show(tr("준비 완료: 템플릿 %1개, 비교 %2회 (본인 %3 / 타인 %4) · 시드 %5")
                          .arg(TextFormat::count(p.enrollSamples.size() + p.probeSamples.size()))
                          .arg(TextFormat::count(p.comparisons.size()))
                          .arg(TextFormat::count(p.genuineCount()))
                          .arg(TextFormat::count(p.impostorCount()))
                          .arg(p.seed),
                      StatusLabel::Kind::Ok);
        m_start->setEnabled(true);
    } else {
        m_ready->show(why, StatusLabel::Kind::Warning);
        m_start->setEnabled(false);
    }
    m_check->setEnabled(m_start->isEnabled());
}

// interactive: 결과를 대화상자로 알림 / askToContinue: 문제가 있으면 계속할지 물어봄
bool RunPage::preflight(bool interactive, bool askToContinue) {
    saveSettings();
    QString why;
    if (!m_state->readyToRun(&why)) {
        if (interactive || askToContinue) QMessageBox::warning(this, tr("실행할 수 없음"), why);
        else onLog(2, why);
        return false;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const std::vector<std::string> issues = fpe::Evaluation::preflight(*m_state->database(), *m_state->plan(), m_state->makeRunConfig());
    QApplication::restoreOverrideCursor();
    if (issues.empty()) {
        if (interactive) QMessageBox::information(this, tr("사전 점검"), tr("문제가 발견되지 않았습니다."));
        onLog(0, tr("사전 점검 통과"));
        return true;
    }
    QStringList lines;
    for (const std::string& issue : issues) {
        lines << "• " + uiText(issue);
        onLog(1, tr("사전 점검: ") + uiText(issue));
    }
    if (interactive) {
        QMessageBox::warning(this, tr("사전 점검"), tr("다음 문제가 있습니다:\n\n") + lines.join("\n"));
        return false;
    }
    if (!askToContinue) return true;  // 자동 실행: 문제 영상은 FTE/FTA로 집계된다
    return QMessageBox::question(this, tr("사전 점검"),
                                 tr("다음 문제가 있습니다:\n\n%1\n\n그래도 평가를 시작할까요? (문제 영상은 FTE/FTA로 집계됩니다)").arg(lines.join("\n")),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

void RunPage::start(bool interactive) {
    if (m_thread || !preflight(false, interactive)) return;
    m_state->saveSettings();
    m_log->clear();
    onLog(0, tr("평가 시작"));
    auto plan = std::make_shared<const fpe::Plan>(*m_state->plan());  // 평가는 계획의 복사본을 가진다
    launch(new EvaluationThread(m_state->database(), plan, m_state->makeRunConfig(), this));
}

void RunPage::startRetry() {
    const AppState::Result& previous = m_state->result();
    if (m_thread || !previous.valid()) return;
    std::vector<fpe::CallStatus> statuses;
    QStringList names;
    for (const auto& [box, status] : m_retryStatuses)
        if (box->isChecked()) statuses.push_back(status), names << box->text();

    // 다시 실행할 호출 수를 미리 센다
    auto selected = [&](fpe::CallStatus s) { return std::find(statuses.begin(), statuses.end(), s) != statuses.end(); };
    size_t count = 0;
    for (const fpe::ExtractRecord& r : previous.run->enrolls) count += r.done && selected(r.status);
    for (const fpe::ExtractRecord& r : previous.run->attempts) count += r.done && selected(r.status);
    for (const fpe::CompareRecord& r : previous.run->compares) count += (r.done && selected(r.status)) || !r.done;
    if (count == 0) {
        QMessageBox::information(this, tr("재수행"), tr("선택한 상태(%1)의 호출이 없습니다.").arg(names.join(", ")));
        return;
    }
    if (QMessageBox::question(this, tr("오류 건 재수행"),
                              tr("직전 평가에서 %1 상태였던 호출 약 %2건(과 그 결과에 의존하는 비교)만 다시 실행합니다.\n"
                                 "나머지 결과는 그대로 가져와 새 결과 폴더를 만듭니다. 계속할까요?")
                                  .arg(names.join(", "))
                                  .arg(count)) != QMessageBox::Yes)
        return;

    saveSettings();
    fpe::RunConfig config = previous.run->config;  // 원래 평가와 같은 알고리즘·센서
    config.workers = m_state->runSettings().workers;
    config.extractTimeoutMs = m_state->runSettings().extractTimeoutMs;
    config.compareTimeoutMs = m_state->runSettings().compareTimeoutMs;
    m_log->clear();
    onLog(0, tr("오류 건 재수행: %1 (%2)").arg(pathq(previous.run->runDir), names.join(", ")));
    auto* thread = new EvaluationThread(previous.db, previous.plan, config, this);
    thread->setRetry(previous.run, statuses);
    launch(thread);
}

void RunPage::launch(EvaluationThread* thread) {
    m_thread = thread;
    connect(m_thread, &EvaluationThread::progressed, this, &RunPage::onProgress);
    connect(m_thread, &EvaluationThread::logged, this, &RunPage::onLog);
    connect(m_thread, &QThread::finished, this, &RunPage::onFinished);
    m_start->setEnabled(false);
    m_check->setEnabled(false);
    m_retry->setEnabled(false);
    m_stop->setEnabled(true);
    setSettingsEnabled(false);
    m_bar->setValue(0);
    m_outcome->clear();
    m_lastPercent = -1;
    m_state->setRunning(true);
    m_thread->start();
}

void RunPage::stop() {
    if (!m_thread) return;
    m_stop->setEnabled(false);
    onLog(1, tr("강제 종료 요청: 실행 중인 알고리즘 프로세스를 종료합니다"));
    m_thread->requestStop();
}

void RunPage::onProgress(const fpe::Progress& p) {
    const QString phaseNames[] = {tr("준비"), tr("템플릿 추출 (등록 · 인식)"), tr("비교"), tr("마무리"), tr("완료")};
    m_phase->setText(tr("%1 — %2 / %3").arg(phaseNames[static_cast<int>(p.phase)], TextFormat::count(p.done), TextFormat::count(p.total)));
    if (p.overallTotal) {
        m_bar->setValue(static_cast<int>(1000.0 * p.overallDone / p.overallTotal));
        const int percent = static_cast<int>(100.0 * p.overallDone / p.overallTotal);
        if (percent != m_lastPercent) emit progressChanged(m_lastPercent = percent);  // 사이드바 단계 표시용 (1% 단위)
    }
    const QString ok = Theme::hex(Theme::Role::Ok), warning = Theme::hex(Theme::Role::Warning), error = Theme::hex(Theme::Role::Error);
    m_counters->setText(tr("성공 <b style='color:%7'>%1</b> · 실패 반환 <b>%2</b> · 시간 초과 <b style='color:%8'>%3</b> · "
                           "충돌 <b style='color:%9'>%4</b> · 출력 불일치 <b style='color:%9'>%5</b> · 실행 중 프로세스 %6")
                            .arg(TextFormat::count(p.ok), TextFormat::count(p.failed), TextFormat::count(p.timeouts), TextFormat::count(p.crashes),
                                 TextFormat::count(p.mismatches), QString::number(p.workersAlive), ok, warning, error));
    m_timing->setText(tr("경과 %1 · 남은 시간 %2 · 초당 %3회 호출").arg(TextFormat::duration(p.elapsedSec), TextFormat::duration(p.etaSec)).arg(p.perSecond, 0, 'f', 1));
}

void RunPage::onLog(int level, const QString& text) {
    const QString time = QDateTime::currentDateTime().toString("HH:mm:ss");
    const Theme::Role role = level == 2 ? Theme::Role::Error : level == 1 ? Theme::Role::Warning : Theme::Role::Text;
    m_log->appendHtml(QString("<span style='color:%1'>%2</span> <span style='color:%3'>%4</span>")
                          .arg(Theme::hex(Theme::Role::Muted), time, Theme::hex(role), text.toHtmlEscaped()));
    m_log->verticalScrollBar()->setValue(m_log->verticalScrollBar()->maximum());
}

void RunPage::onFinished() {
    EvaluationThread* thread = m_thread;
    m_thread = nullptr;
    thread->deleteLater();  // 이 함수가 끝난 뒤 Qt 이벤트 루프에서 지워진다 (아래에서 아직 써도 안전)
    m_stop->setEnabled(false);
    setSettingsEnabled(true);
    m_state->setRunning(false);
    refreshReady();

    const std::shared_ptr<fpe::RunResult> run = thread->result();
    if (!run) {
        const QString error = thread->errorMessage().isEmpty() ? tr("알 수 없는 오류") : thread->errorMessage();
        m_phase->setText(tr("실패"));
        onLog(2, error);
        QMessageBox::critical(this, tr("평가 실패"), error);
        return;
    }
    m_phase->setText(run->cancelled ? tr("중단됨 — 완료된 비교까지 집계했습니다") : tr("완료 — %1").arg(TextFormat::duration(run->elapsedSec)));
    if (!run->cancelled) m_bar->setValue(1000);
    // 끝나자마자 오류가 있었는지 보여 준다 (자세한 건은 결과 화면의 실패 목록)
    const fpe::StatusCounts summary = fpe::StatusCounts::from(*thread->plan(), *run);
    const StatusLabel::Kind kind = summary.problems() ? StatusLabel::Kind::Error
                                   : summary.calls() > summary.total(fpe::CallStatus::Ok) ? StatusLabel::Kind::Warning
                                                                                          : StatusLabel::Kind::Ok;
    const std::string causes = summary.describe();
    m_outcome->show(causes.empty() ? tr("호출 %1회 모두 성공").arg(TextFormat::count(summary.calls()))
                                   : tr("호출 %1회 중 %2").arg(TextFormat::count(summary.calls()), qs(causes)),
                    kind);
    onLog(run->cancelled ? 1 : 0, tr("결과 폴더: %1").arg(pathq(run->runDir)));
    m_state->setResult({thread->database(), thread->plan(), run});
    m_retry->setEnabled(true);
    emit finished();
}

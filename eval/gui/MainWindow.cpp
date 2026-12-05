#include "MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QScrollArea>
#include <QStatusBar>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

#include "ReportPage.h"
#include "ResultsPage.h"
#include "RulesPage.h"
#include "RunPage.h"
#include "SetupPage.h"
#include "TextFormat.h"

namespace {
enum Page { kSetup = 0, kRules, kRun, kResults, kReport };
}

MainWindow::MainWindow() : m_state(new AppState(this)) {
    setWindowTitle(tr("FpEval — 지문인식 알고리즘 성능 평가"));
    m_state->loadSettings();

    auto* central = new QWidget(this);
    auto* layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // 페이지들: 모두 같은 AppState를 받는다
    m_pages = new QStackedWidget(this);
    m_pages->setObjectName("pages");
    m_runPage = new RunPage(m_state, this);
    // 단계마다 머리말: 이 단계에서 무엇을 하는지 처음 쓰는 사람도 알 수 있게 쉬운 말로 적는다
    struct Step {
        QString title, description, next;
        QWidget* page;
    };
    const Step steps[] = {
        {tr("시험 설정"),
         tr("평가할 지문인식 알고리즘(DLL)과 지문 영상 DB를 고릅니다. FpEval은 이 DLL의 KISA_Enroll · KISA_Attempt · "
            "KISA_Compare 함수를 직접 불러 지문을 등록하고 서로 비교한 뒤, 알고리즘이 얼마나 정확한지와 "
            "오류 없이 동작하는지를 측정합니다."),
         tr("다음: 시험 규칙"), new SetupPage(m_state, this)},
        {tr("시험 규칙"),
         tr("어떤 영상을 등록하고 어떤 영상끼리 비교할지 정합니다. 같은 손가락끼리의 본인 비교로는 본인을 잘못 거부하는 "
            "비율(FNMR)을, 다른 손가락끼리의 타인 비교로는 타인을 잘못 받아들이는 비율(FMR)을 잽니다. "
            "실제로 실행될 비교 목록은 오른쪽에서 확인합니다."),
         tr("다음: 실행"), new RulesPage(m_state, this)},
        {tr("실행"),
         tr("계획한 등록과 비교를 실제로 실행합니다. 알고리즘은 별도 프로세스에서 돌기 때문에 멈추거나 죽어도 평가는 "
            "계속되고, 그 호출은 시간 초과 · 충돌 · 출력 불일치로 기록됩니다. 실행 중에는 언제든 강제 종료할 수 있습니다."),
         tr("다음: 결과 보기"), m_runPage},
        {tr("결과"),
         tr("비교 점수로 오류율을 계산한 결과입니다. EER은 본인 거부율과 타인 수락률이 같아지는 지점의 값으로, "
            "낮을수록 정확한 알고리즘입니다. 위쪽 카드에 마우스를 올리면 각 지표의 뜻이 나옵니다."),
         tr("다음: 리포트 만들기"), new ResultsPage(m_state, this)},
        {tr("리포트"),
         tr("결과를 HTML · Word 문서로 정리하고, 그래프를 SVG · PDF · EMF 벡터 파일로 따로 저장합니다. "
            "넣을 항목과 적용할 수식을 고른 뒤 \"리포트 만들기\"를 누르세요."),
         QString(), new ReportPage(m_state, this)},
    };
    const int stepCount = static_cast<int>(std::size(steps));
    for (int i = 0; i < stepCount; ++i) {
        auto* header = new PageHeader(i + 1, stepCount, steps[i].title, steps[i].description, steps[i].next, this);
        connect(header, &PageHeader::nextRequested, this, [this, i] { m_steps->setCurrentRow(i + 1); });
        m_headers.push_back(header);
        m_pages->addWidget(wrapPage(header, steps[i].page));
    }
    layout->addWidget(buildSidebar());
    layout->addWidget(m_pages, 1);
    setCentralWidget(central);

    connect(m_steps, &QListWidget::currentRowChanged, m_pages, &QStackedWidget::setCurrentIndex);
    connect(m_runPage, &RunPage::finished, this, [this] { m_steps->setCurrentRow(kResults); });
    connect(m_runPage, &RunPage::progressChanged, this, [this](int percent) {
        m_runPercent = percent;
        updateSteps();
    });
    connect(m_state, &AppState::runningChanged, this, [this](bool running) {
        if (!running) m_runPercent = -1;
        updateSteps();  // 평가 중에는 입력(설정, 규칙) 단계가 잠긴다
        updateStatus();
    });
    for (auto signal : {&AppState::setupChanged, &AppState::planChanged, &AppState::resultChanged, &AppState::metricsChanged,
                        &AppState::reportChanged}) {
        connect(m_state, signal, this, &MainWindow::updateStatus);
        connect(m_state, signal, this, &MainWindow::updateSteps);
    }

    buildMenu();
    m_steps->setCurrentRow(kSetup);
    updateStatus();
    updateSteps();
    fitToScreen();
}

QWidget* MainWindow::wrapPage(PageHeader* header, QWidget* page) {
    // 창이 페이지보다 작으면(작은 노트북, 프로젝터) 잘리지 않고 스크롤된다
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName("pageScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    auto* wrapper = new QWidget(scroll);
    auto* wrapperLayout = new QVBoxLayout(wrapper);
    wrapperLayout->setContentsMargins(22, 18, 22, 18);
    wrapperLayout->setSpacing(14);
    wrapperLayout->addWidget(header);
    wrapperLayout->addWidget(page, 1);
    wrapper->setMinimumSize(980, 600);
    scroll->setWidget(wrapper);
    return scroll;
}

// 기본 크기 1280 × 820을 쓰되, 화면이 작으면(1366 × 768, 150% 배율 노트북 등) 화면 안에 들어오게 줄인다
void MainWindow::fitToScreen() {
    const QScreen* screen = QApplication::primaryScreen();
    if (!screen) {
        resize(1280, 820);
        return;
    }
    const QRect available = screen->availableGeometry();
    const int width = std::min(1280, available.width() - 40);
    const int height = std::min(820, available.height() - 60);  // 제목 표시줄 높이만큼 남긴다
    resize(width, height);
    move(available.left() + (available.width() - width) / 2, available.top() + std::max(0, (available.height() - height - 30) / 2));
}

QWidget* MainWindow::buildSidebar() {
    auto* sidebar = new QWidget(this);
    sidebar->setObjectName("sidebar");
    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(0, 18, 0, 12);
    layout->setSpacing(0);
    auto* brand = new QLabel(tr("FpEval"), sidebar);
    brand->setObjectName("brand");
    auto* subtitle = new QLabel(tr("지문인식 알고리즘 성능 평가"), sidebar);
    subtitle->setObjectName("brandSub");
    m_steps = new StepList(sidebar);
    for (const QString& step : {tr("시험 설정"), tr("시험 규칙"), tr("실행"), tr("결과"), tr("리포트")}) m_steps->addStep(step);
    auto* foot = new QLabel(tr("K-NBTC 지문 DLL 규격\nKISA_Enroll · Attempt · Compare"), sidebar);
    foot->setObjectName("sidebarFoot");
    layout->addWidget(brand);
    layout->addSpacing(2);
    layout->addWidget(subtitle);
    layout->addSpacing(18);
    layout->addWidget(m_steps, 1);
    layout->addWidget(foot);
    sidebar->setFixedWidth(220);
    return sidebar;
}

void MainWindow::updateSteps() {
    using State = StepList::State;
    const bool running = m_state->isRunning();
    const AppState::DllStatus& dll = m_state->dll();
    const auto db = m_state->database();
    const auto plan = m_state->plan();
    const AppState::Result& result = m_state->result();

    // 1. 시험 설정
    QString setup;
    if (!dll.ok) setup = tr("DLL을 고르세요");
    else if (m_state->isDatabaseLoading()) setup = tr("DB 읽는 중…");
    else if (!db) setup = tr("테스트 DB를 고르세요");
    else setup = tr("%1 · DB %2장").arg(QFileInfo(dll.path).fileName()).arg(db->samples().size());
    m_steps->setStep(kSetup, running ? State::Locked : (dll.ok && db ? State::Done : State::Pending), setup);
    m_headers[kSetup]->setNextEnabled(dll.ok && db != nullptr, tr("알고리즘 DLL과 테스트 DB를 먼저 고르세요."));

    // 2. 시험 규칙
    const QString rules = plan && !plan->comparisons.empty()
                              ? tr("비교 %1회 · 시드 %2").arg(TextFormat::count(plan->comparisons.size())).arg(plan->seed)
                              : tr("DB를 고르면 계획이 생깁니다");
    m_steps->setStep(kRules, running ? State::Locked : (plan && !plan->comparisons.empty() ? State::Done : State::Pending), rules);
    m_headers[kRules]->setNextEnabled(plan && !plan->comparisons.empty(), tr("비교할 쌍이 있어야 실행할 수 있습니다."));
    m_headers[kRun]->setNextEnabled(result.valid() && !running, tr("평가가 끝나면 결과를 볼 수 있습니다."));
    m_headers[kResults]->setNextEnabled(result.valid(), tr("평가 결과가 있어야 리포트를 만들 수 있습니다."));

    // 3. 실행
    QString run = tr("평가 시작 전");
    if (running) run = m_runPercent >= 0 ? tr("실행 중 · %1%").arg(m_runPercent) : tr("실행 중");
    else if (result.valid()) run = result.run->cancelled ? tr("중단됨 (완료분 집계)") : tr("완료 · %1").arg(TextFormat::duration(result.run->elapsedSec));
    m_steps->setStep(kRun, result.valid() && !running ? State::Done : State::Pending, run);

    // 4. 결과
    const QString results = result.valid() ? tr("EER %1").arg(TextFormat::percent(m_state->metrics().eer.eer)) : tr("결과 없음");
    m_steps->setStep(kResults, result.valid() ? State::Done : State::Pending, results);

    // 5. 리포트
    const QStringList& files = m_state->reportFiles();
    m_steps->setStep(kReport, files.isEmpty() ? State::Pending : State::Done,
                     files.isEmpty() ? (result.valid() ? tr("리포트를 만드세요") : tr("결과가 있어야 합니다")) : tr("파일 %1개 생성").arg(files.size()));
}

void MainWindow::captureScreens(const QString& dir, const QString& dll, const QString& db, int iType, bool autorun) {
    QDir().mkpath(dir);  // 폴더가 없으면 처음 화면들이 저장되지 않는다
    if (!dll.isEmpty()) m_state->setDll(dll);
    if (!db.isEmpty()) m_state->setDatabase(db, fpe::NamingScheme::Auto);
    while (m_state->isDatabaseLoading()) {  // DB는 백그라운드에서 읽으므로 끝날 때까지 기다린다
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
    if (iType > 0) m_state->setIType(iType);
    AppState::Folders folders = m_state->folders();
    folders.output = dir + "/runs";
    folders.templates = dir + "/templates";
    m_state->setFolders(folders);
    auto shot = [this, dir](int page, const QString& name) {
        m_steps->setCurrentRow(page);
        for (int i = 0; i < 5; ++i) QApplication::processEvents();
        grab().save(dir + "/" + name + ".png");
    };
    shot(kSetup, "1_setup");
    shot(kRules, "2_rules");
    shot(kRun, "3_run_ready");
    if (!autorun) {
        QTimer::singleShot(0, qApp, &QApplication::quit);
        return;
    }
    connect(m_runPage, &RunPage::finished, this, [=] {
        shot(kRun, "3_run_done");
        shot(kResults, "4_results");
        shot(kReport, "5_report");
        QTimer::singleShot(0, qApp, &QApplication::quit);
    });
    QTimer::singleShot(1500, this, [=] {
        if (m_runPage->isRunning()) shot(kRun, "3_run_progress");
    });
    m_runPage->startUnattended();
}

void MainWindow::buildMenu() {
    QMenu* file = menuBar()->addMenu(tr("파일(&F)"));
    for (int page = kSetup; page <= kReport; ++page)  // Ctrl+1 ~ Ctrl+5 로 단계 이동 (시연할 때 편하다)
        file->addAction(tr("%1단계로 이동").arg(page + 1), QKeySequence(Qt::CTRL | (Qt::Key_1 + page)), this, [this, page] {
            if (m_steps->item(page)->flags() & Qt::ItemIsEnabled) m_steps->setCurrentRow(page);
        });
    file->addSeparator();
    file->addAction(tr("종료"), QKeySequence::Quit, this, &QWidget::close);
    QMenu* help = menuBar()->addMenu(tr("도움말(&H)"));
    help->addAction(tr("FpEval 정보 / 오픈소스 고지"), this, &MainWindow::showAbout);
}

void MainWindow::updateStatus() {
    QStringList parts;
    const AppState::DllStatus& dll = m_state->dll();
    parts << (dll.ok ? tr("알고리즘: %1 (%2비트)").arg(QFileInfo(dll.path).fileName()).arg(dll.bits) : tr("알고리즘: 선택 안 함"));
    if (m_state->isDatabaseLoading()) parts << tr("DB: 읽는 중…");
    else parts << (m_state->database() ? tr("DB: %1장").arg(m_state->database()->samples().size()) : tr("DB: 선택 안 함"));
    if (m_state->plan()) parts << tr("비교 %1회").arg(TextFormat::count(m_state->plan()->comparisons.size()));
    if (m_state->isRunning()) parts << tr("● 평가 실행 중");
    else if (m_state->result().valid())
        parts << (m_state->result().run->cancelled ? tr("마지막 평가: 중단됨") : tr("마지막 평가: 완료 (%1)").arg(pathq(m_state->result().run->runDir.filename())));
    statusBar()->showMessage(parts.join("   |   "));
}

void MainWindow::showAbout() {
    QMessageBox::about(this, tr("FpEval 정보"),
                       tr("<h3>FpEval — 지문인식 알고리즘 성능 평가 프로그램</h3>"
                          "<p>SME3007 고급객체지향프로그래밍 팀 프로젝트</p>"
                          "<p>K-NBTC(KISA) 지문인식 DLL 규격(KISA_Enroll / KISA_Attempt / KISA_Compare)의 "
                          "알고리즘을 테스트 DB로 평가하고 리포트를 생성합니다.</p>"
                          "<h4>사용한 공개 라이브러리</h4>"
                          "<ul><li><b>Qt 6.8</b> (Qt Core / Gui / Widgets / Svg) — GUI 구성, LGPL v3, "
                          "<a href='https://www.qt.io'>https://www.qt.io</a> (동적 링크)</li></ul>"
                          "<p>평가 엔진·지표·차트(SVG/PDF/EMF)·DOCX/ZIP·TIFF/BMP 읽기·SHA-256은 직접 구현했습니다.</p>"));
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (m_runPage->isRunning()) {
        if (QMessageBox::question(this, tr("평가 실행 중"), tr("평가가 실행 중입니다. 중단하고 종료할까요?")) != QMessageBox::Yes) {
            event->ignore();
            return;
        }
        m_runPage->stop();
    }
    m_state->saveSettings();
    event->accept();
}

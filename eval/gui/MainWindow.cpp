#include "MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QScrollArea>
#include <QVBoxLayout>

#include "PageHeader.h"
#include "ReportPage.h"
#include "ResultsPage.h"
#include "RulesPage.h"
#include "RunPage.h"
#include "SetupPage.h"
#include "TextFormat.h"
#include "Theme.h"

namespace {
enum Page { kSetup = 0, kRules, kRun, kResults, kReport };
}

MainWindow::MainWindow() : m_state(new AppState(this)) {
    setWindowTitle(tr("FpEval — 지문인식 알고리즘 성능 평가"));
    m_state->loadSettings();

    // 다섯 단계 화면: 모두 같은 AppState를 받는다
    m_runPage = new RunPage(m_state, this);
    m_stepPages = {new SetupPage(m_state, this), new RulesPage(m_state, this), m_runPage, new ResultsPage(m_state, this),
                   new ReportPage(m_state, this)};
    m_pages = new QStackedWidget(this);
    for (int i = 0; i < m_stepPages.size(); ++i) m_pages->addWidget(buildDocument(m_stepPages[i], i, static_cast<int>(m_stepPages.size())));

    auto* desk = new QWidget(this);
    desk->setObjectName("desk");
    auto* layout = new QHBoxLayout(desk);
    const int s16 = Theme::space(Theme::Space::L);
    layout->setContentsMargins(s16, s16, s16, s16);
    layout->setSpacing(s16);
    layout->addWidget(buildIndex());
    layout->addWidget(m_pages, 1);
    setCentralWidget(desk);

    connect(m_steps, &QListWidget::currentRowChanged, m_pages, &QStackedWidget::setCurrentIndex);
    connect(m_runPage, &RunPage::finished, this, [this] { m_steps->setCurrentRow(kResults); });
    connect(static_cast<ResultsPage*>(m_stepPages[kResults]), &ResultsPage::runRequested, this, [this] { m_steps->setCurrentRow(kRun); });
    connect(m_runPage, &RunPage::progressChanged, this, [this](int percent) {
        m_runPercent = percent;
        updateSteps();
    });
    connect(m_state, &AppState::runningChanged, this, [this](bool running) {
        if (!running) m_runPercent = -1;
        updateSteps();  // 평가 중에는 입력(설정, 규칙) 단계가 잠긴다
        updateSummary();
    });
    for (auto signal : {&AppState::setupChanged, &AppState::planChanged, &AppState::resultChanged, &AppState::metricsChanged,
                        &AppState::reportChanged}) {
        connect(m_state, signal, this, &MainWindow::updateSummary);
        connect(m_state, signal, this, &MainWindow::updateSteps);
    }

    buildMenu();
    m_steps->setCurrentRow(kSetup);
    updateSummary();
    updateSteps();
    fitToScreen();
}

// [템플릿 메서드] 틀(머리말 → 내용 → 아래)은 여기서 정하고, 내용과 글은 StepPage의 가상 함수가 채운다
QWidget* MainWindow::buildDocument(StepPage* page, int step, int count) {
    auto* paper = new QFrame(this);
    paper->setObjectName("paper");
    auto* layout = new QVBoxLayout(paper);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(new PageHeader(step + 1, count, page->title(), page->description(), page->headerActions(), paper));

    // 내용: 창이 작으면(작은 노트북, 프로젝터) 잘리지 않고 이 부분만 스크롤된다. 머리말과 아래 버튼은 늘 보인다.
    auto* scroll = new QScrollArea(paper);
    scroll->setObjectName("pageScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    auto* wrapper = new QWidget(scroll);
    auto* wrapperLayout = new QVBoxLayout(wrapper);
    wrapperLayout->setContentsMargins(Theme::space(Theme::Space::XXL), 0, Theme::space(Theme::Space::XXL), Theme::space(Theme::Space::S));
    wrapperLayout->addWidget(page, 1);
    scroll->setWidget(wrapper);
    layout->addWidget(scroll, 1);

    const QString prev = step > 0 ? tr("이전: %1").arg(m_stepPages[step - 1]->title()) : QString();
    auto* footer = new PageFooter(prev, page->nextLabel(), page->nextIsPrimary(), page->footerActions(), paper);
    connect(footer, &PageFooter::prevRequested, this, [this, step] { m_steps->setCurrentRow(step - 1); });
    connect(footer, &PageFooter::nextRequested, this, [this, step] { m_steps->setCurrentRow(step + 1); });
    m_footers.push_back(footer);
    layout->addWidget(footer);
    return paper;
}

// 기본 크기 1280 × 820을 쓰되, 화면이 작으면(1366 × 768, 150% 배율 노트북 등) 화면 안에 들어오게 줄인다
void MainWindow::fitToScreen() {
    setMinimumSize(1024, 640);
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

QWidget* MainWindow::buildIndex() {
    auto* index = new QWidget(this);
    index->setObjectName("index");
    auto* layout = new QVBoxLayout(index);
    layout->setContentsMargins(Theme::space(Theme::Space::XS), Theme::space(Theme::Space::S), 0, Theme::space(Theme::Space::XS));
    layout->setSpacing(0);
    auto* brand = new QLabel(tr("FpEval"), index);
    brand->setObjectName("brand");
    auto* subtitle = new QLabel(tr("지문인식 알고리즘 성능 평가"), index);
    subtitle->setObjectName("brandSub");
    m_steps = new StepList(index);
    for (StepPage* page : m_stepPages) m_steps->addStep(page->title());
    auto* foot = new QLabel(tr("K-NBTC 지문 DLL 규격\nKISA_Enroll · Attempt · Compare"), index);
    foot->setObjectName("indexFoot");
    for (QLabel* label : {brand, subtitle, foot}) label->setContentsMargins(Theme::space(Theme::Space::M), 0, 0, 0);
    layout->addWidget(brand);
    layout->addWidget(subtitle);
    layout->addSpacing(Theme::space(Theme::Space::XL));
    layout->addWidget(m_steps, 1);
    layout->addWidget(foot);
    index->setFixedWidth(200);
    return index;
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
    m_footers[kSetup]->setNextEnabled(dll.ok && db != nullptr, tr("알고리즘 DLL과 테스트 DB를 먼저 고르세요."));

    // 2. 시험 규칙
    const bool havePlan = plan && !plan->comparisons.empty();
    const QString rules = havePlan ? tr("비교 %1회 · 시드 %2").arg(TextFormat::count(plan->comparisons.size())).arg(plan->seed)
                                   : tr("DB를 고르면 계획이 생깁니다");
    m_steps->setStep(kRules, running ? State::Locked : (havePlan ? State::Done : State::Pending), rules);
    m_footers[kRules]->setNextEnabled(havePlan, tr("비교할 쌍이 있어야 실행할 수 있습니다."));

    // 3. 실행
    QString run = tr("평가 시작 전");
    if (running) run = m_runPercent >= 0 ? tr("실행 중 · %1%").arg(m_runPercent) : tr("실행 중");
    else if (result.valid()) run = result.run->cancelled ? tr("중단됨 (완료분 집계)") : tr("완료 · %1").arg(TextFormat::duration(result.run->elapsedSec));
    m_steps->setStep(kRun, result.valid() && !running ? State::Done : State::Pending, run);
    m_footers[kRun]->setNextEnabled(result.valid() && !running, tr("평가가 끝나면 결과를 볼 수 있습니다."));

    // 4. 결과
    const QString results = result.valid() ? tr("EER %1").arg(TextFormat::percent(m_state->metrics().eer.eer)) : tr("결과 없음");
    m_steps->setStep(kResults, result.valid() ? State::Done : State::Pending, results);
    m_footers[kResults]->setNextEnabled(result.valid(), tr("평가 결과가 있어야 리포트를 만들 수 있습니다."));

    // 5. 리포트
    const QStringList& files = m_state->reportFiles();
    m_steps->setStep(kReport, files.isEmpty() ? State::Pending : State::Done,
                     files.isEmpty() ? (result.valid() ? tr("리포트를 만드세요") : tr("결과가 있어야 합니다")) : tr("파일 %1개 생성").arg(files.size()));
}

void MainWindow::buildMenu() {
    QMenu* file = menuBar()->addMenu(tr("파일(&F)"));
    for (int page = kSetup; page <= kReport; ++page)  // Ctrl+1 ~ Ctrl+5 로 단계 이동 (시연할 때 편하다)
        file->addAction(tr("%1단계: %2").arg(page + 1).arg(m_stepPages[page]->title()), QKeySequence(Qt::CTRL | (Qt::Key_1 + page)), this,
                        [this, page] {
                            if (m_steps->item(page)->flags() & Qt::ItemIsEnabled) m_steps->setCurrentRow(page);
                        });
    file->addSeparator();
    file->addAction(tr("종료"), QKeySequence::Quit, this, &QWidget::close);
    QMenu* help = menuBar()->addMenu(tr("도움말(&H)"));
    help->addAction(tr("FpEval 정보 / 오픈소스 고지"), this, &MainWindow::showAbout);
}

void MainWindow::updateSummary() {
    QStringList parts;
    const AppState::DllStatus& dll = m_state->dll();
    parts << (dll.ok ? tr("알고리즘 %1 (%2비트)").arg(QFileInfo(dll.path).fileName()).arg(dll.bits) : tr("알고리즘 선택 안 함"));
    if (m_state->isDatabaseLoading()) parts << tr("DB 읽는 중…");
    else parts << (m_state->database() ? tr("DB %1장").arg(m_state->database()->samples().size()) : tr("DB 선택 안 함"));
    if (m_state->plan()) parts << tr("비교 %1회").arg(TextFormat::count(m_state->plan()->comparisons.size()));
    if (m_state->isRunning()) parts << tr("평가 실행 중");
    else if (m_state->result().valid())
        parts << (m_state->result().run->cancelled ? tr("마지막 평가 중단됨") : tr("마지막 평가 %1").arg(pathq(m_state->result().run->runDir.filename())));
    const QString text = parts.join("  ·  ");
    for (PageFooter* footer : m_footers) footer->setSummary(text);
}

void MainWindow::showAbout() {
    QMessageBox::about(this, tr("FpEval 정보"),
                       tr("<h3>FpEval — 지문인식 알고리즘 성능 평가 프로그램</h3>"
                          "<p>SME3007 고급객체지향프로그래밍 팀 프로젝트</p>"
                          "<p>K-NBTC(KISA) 지문인식 DLL 규격(KISA_Enroll / KISA_Attempt / KISA_Compare)의 "
                          "알고리즘을 테스트 DB로 평가하고 리포트를 생성합니다.</p>"
                          "<h4>사용한 공개 라이브러리 · 글꼴</h4>"
                          "<ul><li><b>Qt 6.8</b> (Qt Core / Gui / Widgets / Svg) — GUI 구성, LGPL v3, "
                          "<a href='https://www.qt.io'>https://www.qt.io</a> (동적 링크)</li>"
                          "<li><b>Pretendard 1.3.9</b> — 화면 글꼴, SIL Open Font License 1.1, "
                          "<a href='https://github.com/orioncactus/pretendard'>github.com/orioncactus/pretendard</a></li></ul>"
                          "<p>평가 엔진·지표·차트(SVG/PDF/EMF)·DOCX/ZIP·TIFF/BMP 읽기·SHA-256·아이콘은 직접 만들었습니다.</p>"));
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

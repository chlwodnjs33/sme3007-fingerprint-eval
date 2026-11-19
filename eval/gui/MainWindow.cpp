#include "MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include "ReportPage.h"
#include "ResultsPage.h"
#include "RulesPage.h"
#include "RunPage.h"
#include "SetupPage.h"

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
    for (QWidget* page : std::initializer_list<QWidget*>{new SetupPage(m_state, this), new RulesPage(m_state, this), m_runPage,
                                                        new ResultsPage(m_state, this), new ReportPage(m_state, this)}) {
        auto* wrapper = new QWidget(this);
        auto* wrapperLayout = new QVBoxLayout(wrapper);
        wrapperLayout->setContentsMargins(22, 18, 22, 18);
        wrapperLayout->addWidget(page);
        m_pages->addWidget(wrapper);
    }
    layout->addWidget(buildSidebar());
    layout->addWidget(m_pages, 1);
    setCentralWidget(central);

    connect(m_navigation, &QListWidget::currentRowChanged, m_pages, &QStackedWidget::setCurrentIndex);
    connect(m_runPage, &RunPage::finished, this, [this] { m_navigation->setCurrentRow(kResults); });
    connect(m_state, &AppState::runningChanged, this, [this](bool running) {
        // 평가 중에는 입력(설정, 규칙)을 바꿀 수 없게 한다
        for (int page : {kSetup, kRules}) {
            QListWidgetItem* item = m_navigation->item(page);
            item->setFlags(running ? item->flags() & ~Qt::ItemIsEnabled : item->flags() | Qt::ItemIsEnabled);
        }
        updateStatus();
    });
    for (auto signal : {&AppState::setupChanged, &AppState::planChanged, &AppState::resultChanged})
        connect(m_state, signal, this, &MainWindow::updateStatus);

    buildMenu();
    m_navigation->setCurrentRow(kSetup);
    updateStatus();
    resize(1280, 820);
}

QWidget* MainWindow::buildSidebar() {
    auto* sidebar = new QWidget(this);
    sidebar->setObjectName("sidebar");
    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(0, 18, 0, 12);
    auto* brand = new QLabel(tr("FpEval"), sidebar);
    brand->setObjectName("brand");
    auto* subtitle = new QLabel(tr("K-NBTC 지문 DLL 평가"), sidebar);
    subtitle->setObjectName("brandSub");
    m_navigation = new QListWidget(sidebar);
    m_navigation->setObjectName("nav");
    for (const QString& step : {tr("1  시험 설정"), tr("2  시험 규칙"), tr("3  실행"), tr("4  결과"), tr("5  리포트")}) m_navigation->addItem(step);
    layout->addWidget(brand);
    layout->addWidget(subtitle);
    layout->addSpacing(16);
    layout->addWidget(m_navigation, 1);
    sidebar->setFixedWidth(190);
    return sidebar;
}

void MainWindow::captureScreens(const QString& dir, const QString& dll, const QString& db, int iType, bool autorun) {
    QDir().mkpath(dir);  // 폴더가 없으면 처음 화면들이 저장되지 않는다
    if (!dll.isEmpty()) m_state->setDll(dll);
    if (!db.isEmpty()) m_state->setDatabase(db, fpe::NamingScheme::Auto);
    if (iType > 0) m_state->setIType(iType);
    AppState::Folders folders = m_state->folders();
    folders.output = dir + "/runs";
    folders.templates = dir + "/templates";
    m_state->setFolders(folders);
    auto shot = [this, dir](int page, const QString& name) {
        m_navigation->setCurrentRow(page);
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
    file->addAction(tr("종료"), QKeySequence::Quit, this, &QWidget::close);
    QMenu* help = menuBar()->addMenu(tr("도움말(&H)"));
    help->addAction(tr("FpEval 정보 / 오픈소스 고지"), this, &MainWindow::showAbout);
}

void MainWindow::updateStatus() {
    QStringList parts;
    const AppState::DllStatus& dll = m_state->dll();
    parts << (dll.ok ? tr("알고리즘: %1 (%2-bit)").arg(QFileInfo(dll.path).fileName()).arg(dll.bits) : tr("알고리즘: 미선택"));
    parts << (m_state->database() ? tr("DB: %1장").arg(m_state->database()->samples().size()) : tr("DB: 미선택"));
    if (m_state->plan()) parts << tr("비교 %1회").arg(m_state->plan()->comparisons.size());
    if (m_state->isRunning()) parts << tr("● 평가 실행 중");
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

#include "MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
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

MainWindow::MainWindow() : st_(new AppState(this)) {
    setWindowTitle(tr("FpEval — 지문인식 알고리즘 성능 평가"));
    st_->loadSettings();

    auto* central = new QWidget(this);
    auto* h = new QHBoxLayout(central);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    auto* side = new QWidget(this);
    side->setObjectName("sidebar");
    auto* sl = new QVBoxLayout(side);
    sl->setContentsMargins(0, 18, 0, 12);
    auto* brand = new QLabel(tr("FpEval"), side);
    brand->setObjectName("brand");
    auto* sub = new QLabel(tr("K-NBTC 지문 DLL 평가"), side);
    sub->setObjectName("brandSub");
    nav_ = new QListWidget(side);
    nav_->setObjectName("nav");
    for (const QString& s : {tr("1  시험 설정"), tr("2  시험 규칙"), tr("3  실행"), tr("4  결과"), tr("5  리포트")}) nav_->addItem(s);
    sl->addWidget(brand);
    sl->addWidget(sub);
    sl->addSpacing(16);
    sl->addWidget(nav_, 1);
    side->setFixedWidth(190);

    pages_ = new QStackedWidget(this);
    pages_->setObjectName("pages");
    run_ = new RunPage(st_, this);
    for (QWidget* p : std::initializer_list<QWidget*>{new SetupPage(st_, this), new RulesPage(st_, this), run_, new ResultsPage(st_, this),
                                                     new ReportPage(st_, this)}) {
        auto* wrap = new QWidget(this);
        auto* wl = new QVBoxLayout(wrap);
        wl->setContentsMargins(22, 18, 22, 18);
        wl->addWidget(p);
        pages_->addWidget(wrap);
    }
    h->addWidget(side);
    h->addWidget(pages_, 1);
    setCentralWidget(central);

    connect(nav_, &QListWidget::currentRowChanged, pages_, &QStackedWidget::setCurrentIndex);
    connect(run_, &RunPage::finished, this, [this] { nav_->setCurrentRow(3); });
    connect(st_, &AppState::runningChanged, this, [this](bool running) {
        // while an evaluation runs, its inputs are frozen
        for (int i : {0, 1}) {
            QListWidgetItem* it = nav_->item(i);
            it->setFlags(running ? it->flags() & ~Qt::ItemIsEnabled : it->flags() | Qt::ItemIsEnabled);
        }
        updateStatus();
    });
    for (auto sig : {&AppState::setupChanged, &AppState::planChanged, &AppState::resultChanged})
        connect(st_, sig, this, &MainWindow::updateStatus);

    buildMenu();
    nav_->setCurrentRow(0);
    updateStatus();
    resize(1280, 820);
}

void MainWindow::captureScreens(const QString& dir, const QString& dll, const QString& db, int iType, bool autorun) {
    if (!dll.isEmpty()) st_->setDll(dll);
    if (!db.isEmpty()) st_->setDatabase(db, fpe::NamingScheme::Auto);
    if (iType > 0) st_->setIType(iType);
    st_->outputDir = dir + "/runs";
    st_->templateDir = dir + "/templates";
    auto shot = [this, dir](int page, const QString& name) {
        nav_->setCurrentRow(page);
        for (int i = 0; i < 5; ++i) QApplication::processEvents();
        grab().save(dir + "/" + name + ".png");
    };
    shot(0, "1_setup");
    shot(1, "2_rules");
    shot(2, "3_run_ready");
    if (!autorun) {
        QTimer::singleShot(0, qApp, &QApplication::quit);
        return;
    }
    connect(run_, &RunPage::finished, this, [=] {
        shot(2, "3_run_done");
        shot(3, "4_results");
        shot(4, "5_report");
        QTimer::singleShot(0, qApp, &QApplication::quit);
    });
    QTimer::singleShot(1500, this, [=] { if (run_->isRunning()) shot(2, "3_run_progress"); });
    run_->startUnattended();
}

void MainWindow::buildMenu() {
    QMenu* f = menuBar()->addMenu(tr("파일(&F)"));
    f->addAction(tr("종료"), QKeySequence::Quit, this, &QWidget::close);
    QMenu* h = menuBar()->addMenu(tr("도움말(&H)"));
    h->addAction(tr("FpEval 정보 / 오픈소스 고지"), this, &MainWindow::showAbout);
}

void MainWindow::updateStatus() {
    QStringList s;
    s << (st_->dllOk ? tr("알고리즘: %1 (%2-bit)").arg(QFileInfo(st_->dllPath).fileName()).arg(st_->dllBits) : tr("알고리즘: 미선택"));
    s << (st_->db ? tr("DB: %1장").arg(st_->db->samples().size()) : tr("DB: 미선택"));
    if (st_->plan) s << tr("비교 %1회").arg(st_->plan->comparisons.size());
    if (st_->running) s << tr("● 평가 실행 중");
    statusBar()->showMessage(s.join("   |   "));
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

void MainWindow::closeEvent(QCloseEvent* e) {
    if (run_->isRunning()) {
        if (QMessageBox::question(this, tr("평가 실행 중"), tr("평가가 실행 중입니다. 중단하고 종료할까요?")) != QMessageBox::Yes) {
            e->ignore();
            return;
        }
        run_->stop();
    }
    st_->saveSettings();
    e->accept();
}

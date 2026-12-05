#include "ScreenshotTour.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTabWidget>
#include <QThread>

#include "AppState.h"
#include "MainWindow.h"
#include "ReportPage.h"
#include "ResultsPage.h"
#include "RunPage.h"
#include "StepList.h"

namespace {
enum Step { kSetup = 0, kRules, kRun, kResults, kReport };
}

ScreenshotTour::ScreenshotTour(MainWindow& window, const QString& folder, const QString& dll, const QString& database, int iType,
                               const QString& errorDll)
    : m_window(window), m_folder(folder), m_dll(dll), m_database(database), m_errorDll(errorDll), m_iType(iType) {
    if (m_dll.isEmpty()) m_dll = findInRepository("build-x64/Release/FpAlgo.dll");
    if (m_dll.isEmpty()) m_dll = findInRepository("algorithm/FpAlgo.dll");  // 설치본
    if (m_database.isEmpty()) m_database = findInRepository("data/FVC2002_DB3_B");
    if (m_iType <= 0) m_iType = 2;
    if (m_errorDll.isEmpty()) m_errorDll = findInRepository("build-x64/eval/Release/dummy_crash.dll");
    if (m_errorDll.isEmpty()) m_errorDll = findInRepository("testdll/dummy_crash.dll");  // 설치본
}

QString ScreenshotTour::findInRepository(const QString& relativePath) const {
    QDir dir(QCoreApplication::applicationDirPath());
    for (int depth = 0; depth < 6; ++depth) {
        if (QFileInfo::exists(dir.filePath(relativePath))) return QDir::toNativeSeparators(dir.filePath(relativePath));
        if (!dir.cdUp()) break;
    }
    return {};
}

void ScreenshotTour::waitUntil(const std::function<bool()>& done, int timeoutMs) {
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < timeoutMs) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
}

void ScreenshotTour::shot(int step, const QString& name) {
    m_window.findChild<StepList*>()->setCurrentRow(step);
    for (int i = 0; i < 8; ++i) QApplication::processEvents();
    m_window.grab().save(m_folder + "/" + name + ".png");
}

void ScreenshotTour::runEvaluation(const QString& progressShot) {
    RunPage* runPage = m_window.findChild<RunPage*>();
    bool finished = false;
    const auto connection = QObject::connect(runPage, &RunPage::finished, &m_window, [&finished] { finished = true; });
    m_window.findChild<StepList*>()->setCurrentRow(kRun);
    runPage->startUnattended();
    // 사전 점검에서 막히면(DLL·DB가 없는 경우) 평가가 시작되지 않는다: 기다리지 않고 넘어간다
    waitUntil([&] { return finished || runPage->isRunning(); }, 3000);
    if (!finished && !runPage->isRunning()) {
        QObject::disconnect(connection);
        return;
    }
    if (!progressShot.isEmpty()) {
        waitUntil([&] { return finished; }, 1200);  // 진행 중인 모습 (짧은 평가면 이미 끝났을 수 있다)
        if (!finished) shot(kRun, progressShot);
    }
    waitUntil([&] { return finished; }, 10 * 60 * 1000);
    QObject::disconnect(connection);
}

void ScreenshotTour::run() {
    QDir().mkpath(m_folder);
    const QString work = m_folder + "/_work";  // 평가 결과 등 작업 파일 (끝나면 지운다)
    QDir().mkpath(work);
    AppState* state = m_window.findChild<AppState*>();
    AppState::Folders folders = state->folders();
    folders.output = work + "/runs";
    folders.templates = work + "/templates";
    folders.reports.clear();
    state->setFolders(folders);

    // 1) 빈 상태
    shot(kSetup, "01_setup_empty");
    shot(kRules, "02_rules_empty");
    shot(kRun, "03_run_empty");
    shot(kResults, "04_results_empty");
    shot(kReport, "05_report_empty");

    // 2) 검증 실패: DLL이 아닌 파일, 지문 영상이 없는 폴더
    const QString badDll = work + "/not_a_dll.dll";
    QFile bad(badDll);
    if (bad.open(QIODevice::WriteOnly)) bad.write("this is not a DLL\n");
    bad.close();
    const QString emptyFolder = work + "/empty_db";
    QDir().mkpath(emptyFolder);
    state->setDll(badDll);
    state->setDatabase(emptyFolder, fpe::NamingScheme::Auto);
    waitUntil([state] { return !state->isDatabaseLoading(); }, 30000);
    shot(kSetup, "06_setup_error");
    shot(kRun, "07_run_blocked");

    // 3) 정상 평가 → 결과 → 리포트
    state->setDll(m_dll);
    state->setDatabase(m_database, fpe::NamingScheme::Auto);
    waitUntil([state] { return !state->isDatabaseLoading(); }, 60000);
    state->setIType(m_iType);
    shot(kSetup, "11_setup");
    shot(kRules, "12_rules");
    shot(kRun, "13_run_ready");
    runEvaluation("14_run_progress");
    shot(kRun, "15_run_done");
    shot(kResults, "16_results");
    auto* tabs = m_window.findChild<ResultsPage*>()->findChild<QTabWidget*>();
    if (tabs) {
        tabs->setCurrentIndex(1);
        shot(kResults, "17_results_distribution");
        tabs->setCurrentIndex(0);
    }
    shot(kReport, "18_report_ready");
    m_window.findChild<ReportPage*>()->generate();
    shot(kReport, "19_report_done");

    // 4) 오류 감지: 일부러 죽는 시험용 DLL (저장소 빌드 또는 설치본의 testdll 폴더)
    if (!m_errorDll.isEmpty()) {
        state->setDll(m_errorDll);
        runEvaluation(QString());
        shot(kRun, "21_run_errors");
        shot(kResults, "22_results_errors");
        if (tabs) {
            tabs->setCurrentIndex(tabs->count() - 1);  // 오류 목록
            shot(kResults, "23_results_failure_list");
            tabs->setCurrentIndex(0);
        }
    }
    QDir(work).removeRecursively();
}

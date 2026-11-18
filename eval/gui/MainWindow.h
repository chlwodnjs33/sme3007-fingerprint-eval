// Main window: step navigation (설정 → 규칙 → 실행 → 결과 → 리포트) and the shared AppState.
#pragma once
#include <QListWidget>
#include <QMainWindow>
#include <QStackedWidget>

#include "AppState.h"

class RunPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    // Automation: select inputs, save a PNG of every page (optionally after running the evaluation), then quit.
    void captureScreens(const QString& dir, const QString& dll, const QString& db, int iType, bool autorun);

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    void buildMenu();
    void updateStatus();
    void showAbout();

    AppState* st_;
    QListWidget* nav_;
    QStackedWidget* pages_;
    RunPage* run_;
};

// 메인 창: 왼쪽 단계 목록(설정 → 규칙 → 실행 → 결과 → 리포트)과 페이지들, 공유 상태(AppState).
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
    // 자동 화면 캡처: 입력을 고르고 각 페이지를 PNG로 저장한다 (autorun이면 평가까지 실행). 끝나면 종료.
    void captureScreens(const QString& dir, const QString& dll, const QString& db, int iType, bool autorun);

protected:
    void closeEvent(QCloseEvent* event) override;  // 평가 중이면 종료를 확인한다

private:
    QWidget* buildSidebar();
    void buildMenu();
    void updateStatus();
    void showAbout();

    AppState* m_state;
    QListWidget* m_navigation;
    QStackedWidget* m_pages;
    RunPage* m_runPage;
};

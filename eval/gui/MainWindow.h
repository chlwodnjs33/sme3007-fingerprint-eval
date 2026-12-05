// 메인 창: 왼쪽 단계 표시(설정 → 규칙 → 실행 → 결과 → 리포트)와 페이지들, 공유 상태(AppState).
#pragma once
#include <QMainWindow>
#include <QStackedWidget>

#include "AppState.h"
#include "PageHeader.h"
#include "StepList.h"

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
    QWidget* wrapPage(PageHeader* header, QWidget* page);  // 머리말 + 여백 + 창이 작을 때 스크롤
    void buildMenu();
    void fitToScreen();
    void updateStatus();
    void updateSteps();  // 단계마다 완료 여부와 한 줄 요약
    void showAbout();

    AppState* m_state;
    StepList* m_steps;
    QStackedWidget* m_pages;
    QList<PageHeader*> m_headers;  // 단계마다 하나 (설명과 다음 단계 버튼)
    RunPage* m_runPage;
    int m_runPercent = -1;  // 실행 중 진행률 (실행 중이 아니면 -1)
};

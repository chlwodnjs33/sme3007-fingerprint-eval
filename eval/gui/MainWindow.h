// 메인 창: 왼쪽에 단계 목차(설정 → 규칙 → 실행 → 결과 → 리포트), 오른쪽에 지금 단계의 문서.
//
// 문서는 모든 단계가 같은 틀이다: 머리말(PageHeader) → 내용(StepPage, 길면 스크롤) → 아래 이전/다음(PageFooter).
// 틀은 여기서 한 번만 만들고, 단계마다 다른 제목·설명·버튼은 각 StepPage가 가상 함수로 알려 준다.
#pragma once
#include <QList>
#include <QMainWindow>
#include <QStackedWidget>

#include "AppState.h"
#include "PageFooter.h"
#include "StepList.h"

class RunPage;
class StepPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();

protected:
    void closeEvent(QCloseEvent* event) override;  // 평가 중이면 종료를 확인한다

private:
    QWidget* buildIndex();                                      // 왼쪽 목차
    QWidget* buildDocument(StepPage* page, int step, int count);  // 머리말 + 내용(스크롤) + 아래 이전/다음
    void buildMenu();
    void fitToScreen();
    void updateSummary();  // 문서 아래 왼쪽의 한 줄 상태
    void updateSteps();    // 단계마다 완료 여부와 한 줄 요약, 다음 버튼을 누를 수 있는지
    void showAbout();

    AppState* m_state;
    StepList* m_steps;
    QStackedWidget* m_pages;
    QList<StepPage*> m_stepPages;
    QList<PageFooter*> m_footers;  // 단계마다 하나
    RunPage* m_runPage;
    int m_runPercent = -1;  // 실행 중 진행률 (실행 중이 아니면 -1)
};

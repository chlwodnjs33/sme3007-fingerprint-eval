// 4단계 화면: 핵심 지표 타일, 성능 지표 표(적용 수식을 바꾸면 바로 다시 계산), 그래프 4종, 오류 목록.
#pragma once
#include <QComboBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QLabel>
#include <QTabWidget>
#include <QTableWidget>
#include <QWidget>

#include "AppState.h"
#include "StepPage.h"
#include "ChartView.h"
#include "EmptyState.h"
#include "MetricTile.h"

class ResultsPage : public StepPage {
    Q_OBJECT
public:
    explicit ResultsPage(AppState* state, QWidget* parent = nullptr);

    // [가상 함수 재정의] 문서 틀(MainWindow)에 들어갈 제목과 설명
    QString title() const override { return tr("결과"); }
    QString description() const override { return tr("비교 점수로 오류율을 계산하고 K-NBTC 기준과 비교한 결과입니다. 지표에 마우스를 올리면 뜻이 나옵니다."); }
    QString nextLabel() const override { return tr("다음: 리포트 만들기"); }
    QList<QWidget*> headerActions() override { return {m_loadButton, m_openButton}; }

signals:
    void runRequested();  // 빈 상태의 "실행으로 가기"

private:
    void refreshMetrics();
    void refreshFailures();
    void loadPreviousRun();

    AppState* m_state;
    QPushButton *m_loadButton, *m_openButton;  // 머리말 오른쪽
    QStackedWidget* m_stack;                   // 0: 결과 없음 안내, 1: 결과
    EmptyState* m_empty;
    QLabel* m_meta;                            // 어떤 평가의 결과인지
    MetricTile *m_eerTile, *m_fmr100Tile, *m_fmr1000Tile, *m_failureTile, *m_errorTile, *m_verdictTile;
    QComboBox* m_failureFilter;
    QTableWidget *m_metricsTable, *m_failures;
    ChartView *m_det, *m_distribution, *m_errorRates, *m_roc;
    QTabWidget* m_tabs;
};

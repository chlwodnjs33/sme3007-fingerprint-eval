// 4단계 화면: 성능 지표 표(적용 수식을 바꾸면 바로 다시 계산), 그래프 4종, 오류 목록.
#pragma once
#include <QComboBox>
#include <QLabel>
#include <QTabWidget>
#include <QTableWidget>
#include <QWidget>

#include "AppState.h"
#include "Widgets.h"

class ResultsPage : public QWidget {
    Q_OBJECT
public:
    explicit ResultsPage(AppState* state, QWidget* parent = nullptr);

private:
    void refreshMetrics();
    void refreshFailures();
    void applyOptions();  // 화면에서 고른 수식 → AppState (지표 다시 계산)
    void loadPreviousRun();

    AppState* m_state;
    QLabel* m_headline;
    QComboBox *m_eerMethod, *m_probeFailure, *m_failureFilter;
    QTableWidget *m_metricsTable, *m_failures;
    ChartView *m_det, *m_distribution, *m_errorRates, *m_roc;
    QTabWidget* m_tabs;
};

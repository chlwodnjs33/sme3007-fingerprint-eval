// 4단계 화면: 핵심 지표 타일, 성능 지표 표(적용 수식을 바꾸면 바로 다시 계산), 그래프 4종, 오류 목록.
#pragma once
#include <QComboBox>
#include <QLabel>
#include <QTabWidget>
#include <QTableWidget>
#include <QWidget>

#include "AppState.h"
#include "ChartView.h"
#include "MetricTile.h"

class ResultsPage : public QWidget {
    Q_OBJECT
public:
    explicit ResultsPage(AppState* state, QWidget* parent = nullptr);

private:
    void refreshMetrics();
    void refreshFailures();
    void loadPreviousRun();

    AppState* m_state;
    QLabel *m_headline, *m_subline;
    MetricTile *m_eerTile, *m_fmr100Tile, *m_fmr1000Tile, *m_failureTile, *m_errorTile, *m_verdictTile;
    QComboBox* m_failureFilter;
    QTableWidget *m_metricsTable, *m_failures;
    ChartView *m_det, *m_distribution, *m_errorRates, *m_roc;
    QTabWidget* m_tabs;
};

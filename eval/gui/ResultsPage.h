// Step 4: metrics (recomputed live when the formula options change), charts, failure list.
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
    void applyOptions();

    AppState* st_;
    QLabel* headline_;
    QComboBox *eerMethod_, *probeFailure_, *failureFilter_;
    QTableWidget *metrics_, *failures_;
    ChartView *det_, *dist_, *rates_, *roc_;
    QTabWidget* tabs_;
};

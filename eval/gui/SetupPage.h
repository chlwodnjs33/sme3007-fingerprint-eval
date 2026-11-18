// Step 1: algorithm DLL, test database, sensor type and output folders.
#pragma once
#include <QComboBox>
#include <QLabel>
#include <QWidget>

#include "AppState.h"
#include "Widgets.h"

class SetupPage : public QWidget {
    Q_OBJECT
public:
    explicit SetupPage(AppState* state, QWidget* parent = nullptr);

private:
    void refresh();
    void updatePreview();

    AppState* st_;
    PathEdit *dll_, *db_, *templates_, *output_, *reports_;
    StatusLabel *dllInfo_, *dbInfo_;
    QComboBox *scheme_, *itype_;
    QLabel* preview_;
    QLabel* previewInfo_;
};

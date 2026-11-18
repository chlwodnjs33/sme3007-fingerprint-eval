// Step 5: report items on/off, formats, generation and opening of the produced files.
#pragma once
#include <QCheckBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QWidget>
#include <vector>

#include "AppState.h"
#include "Widgets.h"

class ReportPage : public QWidget {
    Q_OBJECT
public:
    explicit ReportPage(AppState* state, QWidget* parent = nullptr);

private:
    void generate();
    void refresh();

    AppState* st_;
    struct Item {
        QCheckBox* box;
        bool fpe::ReportItems::*field;
    };
    std::vector<Item> items_;
    QCheckBox *html_, *docx_, *figures_, *csv_;
    QLineEdit *title_, *dbLabel_;
    QSpinBox* bins_;
    PathEdit* dir_;
    QPushButton *generate_, *openDir_;
    QListWidget* files_;
    StatusLabel* status_;
};

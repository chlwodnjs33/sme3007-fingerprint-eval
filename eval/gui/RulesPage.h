// Step 2: test plan rules (enrollment / genuine / impostor), seed, save/load (reproduction, partial evaluation).
#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QWidget>

#include "AppState.h"
#include "Widgets.h"

class RulesPage : public QWidget {
    Q_OBJECT
public:
    explicit RulesPage(AppState* state, QWidget* parent = nullptr);

private:
    void applyPreset(int index);
    void rulesFromControls();
    void controlsFromRules();
    void refreshPlan();
    void updateEnabled();

    AppState* st_;
    bool updating_ = false;
    QComboBox* preset_;
    QComboBox *enroll_, *genuine_, *impostor_;
    QLineEdit* enrollIdx_;
    QSpinBox *enrollK_, *genuineK_, *impostorIdx_, *impostorK_;
    QCheckBox *symmetric_, *shuffle_;
    QLineEdit* seed_;
    QPushButton *newSeed_, *save_, *load_, *useRules_;
    QCheckBox* partial_;
    QSpinBox *partialFirst_, *partialLast_;
    QLabel* partialInfo_;
    StatusLabel* source_;
    QLabel* summary_;
    QTableWidget* preview_;
};

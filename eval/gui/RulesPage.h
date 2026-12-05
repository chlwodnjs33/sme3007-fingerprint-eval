// 2단계 화면: 시험 규칙(등록 / 본인 비교 / 타인 비교), seed, 계획 저장·불러오기(재현, 부분 평가), 계획 미리보기.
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
#include "StatusLabel.h"

class RulesPage : public QWidget {
    Q_OBJECT
public:
    explicit RulesPage(AppState* state, QWidget* parent = nullptr);

private:
    void applyPreset(int index);
    void rulesFromControls();  // 화면 값 → 규칙
    void controlsFromRules();  // 규칙 → 화면 값
    void applyPartial();
    void savePlan();
    void loadPlan();
    void refreshPlan();
    void updateEnabled();
    bool usesRandom() const;

    AppState* m_state;
    bool m_updating = false;  // controlsFromRules 중에는 rulesFromControls를 막는다
    QComboBox* m_preset;
    QComboBox *m_enroll, *m_genuine, *m_impostor;
    QLineEdit* m_enrollIndices;
    QSpinBox *m_enrollK, *m_genuineK, *m_impostorIndex, *m_impostorK;
    QCheckBox *m_symmetric, *m_shuffle;
    QLineEdit* m_seed;
    QPushButton *m_newSeed, *m_save, *m_load, *m_useRules;
    QCheckBox* m_partial;
    QSpinBox *m_partialFirst, *m_partialLast;
    QLabel* m_partialInfo;
    StatusLabel* m_source;
    QLabel* m_summary;
    QTableWidget* m_preview;
};

// 1단계 화면: 알고리즘 DLL, 테스트 DB, 센서 종류(iType), 저장 폴더 선택 + 영상 미리보기.
#pragma once
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>

#include "AppState.h"
#include "PathEdit.h"
#include "StatusLabel.h"
#include "StepPage.h"

class SetupPage : public StepPage {
    Q_OBJECT
public:
    explicit SetupPage(AppState* state, QWidget* parent = nullptr);

    // [가상 함수 재정의] 문서 틀(MainWindow)에 들어갈 제목과 설명
    QString title() const override { return tr("시험 설정"); }
    QString description() const override {
        return tr("평가할 지문인식 DLL과 지문 영상 DB를 고릅니다. FpEval은 DLL의 KISA 함수를 직접 불러 등록 · 비교하고, "
                  "정확도와 오류 동작을 측정합니다.");
    }
    QString nextLabel() const override { return tr("다음: 시험 규칙"); }

private:
    void refresh();  // AppState 값으로 화면을 다시 채운다
    void updatePreview();
    void updateFolders();  // 폴더 칸의 값을 AppState에 넣는다
    QFormLayout* makeForm(QWidget* body);

    AppState* m_state;
    PathEdit *m_dll, *m_database, *m_templates, *m_output, *m_reports;
    StatusLabel *m_dllInfo, *m_databaseInfo;
    QComboBox *m_scheme, *m_iType;
    QLabel *m_preview, *m_previewInfo;
};

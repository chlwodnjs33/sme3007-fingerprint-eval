// 1단계 화면: 알고리즘 DLL, 테스트 DB, 센서 종류(iType), 저장 폴더 선택 + 영상 미리보기.
#pragma once
#include <QComboBox>
#include <QLabel>
#include <QWidget>

#include "AppState.h"
#include "PathEdit.h"
#include "StatusLabel.h"

class SetupPage : public QWidget {
    Q_OBJECT
public:
    explicit SetupPage(AppState* state, QWidget* parent = nullptr);

private:
    void refresh();  // AppState 값으로 화면을 다시 채운다
    void updatePreview();
    void updateFolders();  // 폴더 칸의 값을 AppState에 넣는다

    AppState* m_state;
    PathEdit *m_dll, *m_database, *m_templates, *m_output, *m_reports;
    StatusLabel *m_dllInfo, *m_databaseInfo;
    QComboBox *m_scheme, *m_iType;
    QLabel *m_preview, *m_previewInfo;
};

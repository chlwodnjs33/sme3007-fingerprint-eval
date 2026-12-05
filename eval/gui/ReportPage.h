// 5단계 화면: 리포트 항목 선택(항목별 on/off), 형식, 생성, 만들어진 파일 열기.
#pragma once
#include <QCheckBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QWidget>
#include <vector>

#include "AppState.h"
#include "StepPage.h"
#include "PathEdit.h"
#include "StatusLabel.h"
#include "eval/ReportOptions.h"

class ReportPage : public StepPage {
    Q_OBJECT
public:
    explicit ReportPage(AppState* state, QWidget* parent = nullptr);

    // [가상 함수 재정의] 문서 틀(MainWindow)에 들어갈 제목과 설명
    QString title() const override { return tr("리포트"); }
    QString description() const override { return tr("결과를 HTML · Word 문서로 정리하고 그래프를 SVG · PDF · EMF 벡터 파일로 따로 저장합니다."); }
    QList<QWidget*> footerActions() override { return {m_generate}; }  // 이 화면의 주 버튼은 아래쪽에
    void generate();  // "리포트 만들기" 버튼과 같은 동작 (자동 화면 찍기에서도 부른다)

private:
    void refresh();
    QString reportFolder() const;

    // 체크 상자 하나와 그것이 켜고 끄는 ReportItems 의 멤버
    // [멤버 포인터] bool ReportItems::*  : "ReportItems 안의 어떤 bool 멤버"를 가리킨다
    struct Item {
        QCheckBox* box;
        bool fpe::ReportItems::*field;
    };

    AppState* m_state;
    std::vector<Item> m_items;
    QCheckBox *m_html, *m_docx, *m_figures, *m_csv;
    QLineEdit *m_title, *m_databaseLabel;
    QSpinBox* m_bins;
    PathEdit* m_folder;
    QPushButton *m_generate, *m_openFolder;
    QListWidget* m_files;
    StatusLabel* m_status;
};

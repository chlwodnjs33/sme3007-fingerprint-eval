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
#include "PathEdit.h"
#include "StatusLabel.h"
#include "eval/ReportOptions.h"

class ReportPage : public QWidget {
    Q_OBJECT
public:
    explicit ReportPage(AppState* state, QWidget* parent = nullptr);

private:
    void generate();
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

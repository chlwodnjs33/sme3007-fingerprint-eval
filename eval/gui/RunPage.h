// 3단계 화면: 실행 설정, 사전 점검, 시작 / 강제 종료, 진행 상황, 이벤트 로그, 오류 건 재수행.
#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QWidget>
#include <utility>
#include <vector>

#include "AppState.h"
#include "StepPage.h"
#include "EvaluationThread.h"
#include "MetricTile.h"
#include "StatusLabel.h"

class RunPage : public StepPage {
    Q_OBJECT
public:
    explicit RunPage(AppState* state, QWidget* parent = nullptr);

    // [가상 함수 재정의] 문서 틀(MainWindow)에 들어갈 제목과 설명
    QString title() const override { return tr("실행"); }
    QString description() const override { return tr("계획한 등록과 비교를 실행합니다. 알고리즘이 멈추거나 죽어도 평가는 계속되고, 그 호출은 오류로 기록됩니다."); }
    QString nextLabel() const override { return tr("다음: 결과 보기"); }
    bool nextIsPrimary() const override { return false; }  // 이 화면의 주 버튼은 "평가 시작"
    bool isRunning() const { return m_thread != nullptr; }
    void stop();
    void startUnattended() { start(false); }  // 대화상자 없이 시작 (자동 화면 캡처용)

signals:
    void finished();                    // 평가 결과가 나왔다 (중단된 경우 포함)
    void progressChanged(int percent);  // 전체 진행률이 1% 바뀔 때마다

private:
    void start(bool interactive = true);
    void startRetry();
    void launch(EvaluationThread* thread);
    bool preflight(bool interactive, bool askToContinue);
    void onProgress(const fpe::Progress& p);
    void onLog(int level, const QString& text);
    void onFinished();
    void saveSettings();  // 화면의 설정 값 → AppState
    void refreshReady();
    void setSettingsEnabled(bool enabled);
    void resetCounters();  // 진행 표시를 처음 상태로

    AppState* m_state;
    QSpinBox *m_workers, *m_extractTimeout, *m_compareTimeout;
    QComboBox* m_scorePolicy;
    QCheckBox* m_saveTemplates;
    QPushButton *m_check, *m_start, *m_stop, *m_retry;
    std::vector<std::pair<QCheckBox*, fpe::CallStatus>> m_retryStatuses;  // 재수행할 상태 선택
    StatusLabel *m_ready, *m_outcome;
    QLabel *m_phase, *m_percent;
    MetricTile *m_elapsedTile, *m_etaTile, *m_rateTile, *m_workerTile;               // 시간과 프로세스
    MetricTile *m_okTile, *m_failTile, *m_timeoutTile, *m_crashTile, *m_mismatchTile;  // 상태별 호출 수
    QProgressBar* m_bar;
    QPlainTextEdit* m_log;
    int m_lastPercent = -1;
    EvaluationThread* m_thread = nullptr;  // 실행 중인 평가 (없으면 nullptr)
};

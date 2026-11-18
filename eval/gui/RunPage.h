// Step 3: run settings, preflight, start / force stop, live progress and event log.
#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QThread>
#include <QWidget>
#include <memory>

#include "AppState.h"
#include "Widgets.h"

Q_DECLARE_METATYPE(fpe::Progress)

// Runs one evaluation in a background thread. Progress/log callbacks become queued signals.
class EvaluationThread : public QThread {
    Q_OBJECT
public:
    EvaluationThread(std::shared_ptr<const fpe::Database> db, std::shared_ptr<const fpe::Plan> plan, fpe::RunConfig cfg,
                     QObject* parent = nullptr);
    void requestStop() { eval_.cancel(); }
    void setRetry(std::shared_ptr<const fpe::RunResult> previous, std::vector<fpe::CallStatus> statuses) {
        eval_.setRetry(std::move(previous), std::move(statuses));
    }
    std::shared_ptr<fpe::RunResult> result() const { return result_; }
    std::shared_ptr<const fpe::Database> database() const { return db_; }
    std::shared_ptr<const fpe::Plan> plan() const { return plan_; }

signals:
    void progressed(const fpe::Progress& p);
    void logged(int level, const QString& text);

protected:
    void run() override;

private:
    std::shared_ptr<const fpe::Database> db_;
    std::shared_ptr<const fpe::Plan> plan_;
    fpe::Evaluation eval_;
    std::shared_ptr<fpe::RunResult> result_;
};

class RunPage : public QWidget {
    Q_OBJECT
public:
    explicit RunPage(AppState* state, QWidget* parent = nullptr);
    bool isRunning() const { return thread_ != nullptr; }
    void stop();
    void startUnattended() { start(false); }  // no dialogs (automation / screenshots)

signals:
    void finished();  // evaluation produced a result (also when stopped)

private:
    void start(bool interactive = true);
    void startRetry();
    void launch(EvaluationThread* t);
    bool preflight(bool interactive, bool askToContinue);
    void onProgress(const fpe::Progress& p);
    void onLog(int level, const QString& text);
    void onFinished();
    void syncSettings();
    void refreshReady();

    AppState* st_;
    QSpinBox *workers_, *extractTimeout_, *compareTimeout_;
    QComboBox* scorePolicy_;
    QCheckBox* saveTemplates_;
    QPushButton *check_, *start_, *stop_, *retry_;
    std::vector<std::pair<QCheckBox*, fpe::CallStatus>> retryStatus_;
    StatusLabel* ready_;
    QLabel *phase_, *counters_, *timing_;
    QProgressBar* bar_;
    QPlainTextEdit* log_;
    EvaluationThread* thread_ = nullptr;
};

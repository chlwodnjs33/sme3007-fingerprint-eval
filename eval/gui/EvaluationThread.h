// 평가 한 번을 백그라운드 스레드에서 실행한다 (화면이 멈추지 않도록).
// 평가 엔진의 진행/로그 콜백을 Qt 시그널로 바꿔 화면 스레드에 전달한다.
//
// [상속 + 가상 함수 재정의] QThread를 상속하고 run()을 재정의한다. start()를 부르면 새 스레드에서 run()이 실행된다.
#pragma once
#include <QString>
#include <QThread>
#include <memory>

#include "eval/Evaluation.h"

Q_DECLARE_METATYPE(fpe::Progress)

class EvaluationThread : public QThread {
    Q_OBJECT
public:
    EvaluationThread(std::shared_ptr<const fpe::Database> db, std::shared_ptr<const fpe::Plan> plan, fpe::RunConfig config,
                     QObject* parent = nullptr);

    void requestStop() { m_evaluation.cancel(); }  // 다른 스레드에서 불러도 안전
    void setRetry(std::shared_ptr<const fpe::RunResult> previous, std::vector<fpe::CallStatus> statuses) {
        m_evaluation.setRetry(std::move(previous), std::move(statuses));
    }

    // 스레드가 끝난 뒤에 읽는다
    std::shared_ptr<fpe::RunResult> result() const { return m_result; }  // 실패하면 nullptr
    const QString& errorMessage() const { return m_error; }
    std::shared_ptr<const fpe::Database> database() const { return m_db; }
    std::shared_ptr<const fpe::Plan> plan() const { return m_plan; }

signals:
    void progressed(const fpe::Progress& progress);
    void logged(int level, const QString& text);

protected:
    void run() override;

private:
    std::shared_ptr<const fpe::Database> m_db;  // 평가가 끝날 때까지 DB와 계획이 살아 있도록 함께 가진다
    std::shared_ptr<const fpe::Plan> m_plan;
    fpe::Evaluation m_evaluation;
    std::shared_ptr<fpe::RunResult> m_result;
    QString m_error;
};

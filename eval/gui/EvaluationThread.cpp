#include "EvaluationThread.h"

#include "QtConvert.h"
#include "eval/Errors.h"

EvaluationThread::EvaluationThread(std::shared_ptr<const fpe::Database> db, std::shared_ptr<const fpe::Plan> plan,
                                   fpe::RunConfig config, QObject* parent)
    : QThread(parent), m_db(std::move(db)), m_plan(std::move(plan)), m_evaluation(*m_db, *m_plan, std::move(config)) {}

void EvaluationThread::run() {
    try {
        fpe::RunResult result = m_evaluation.run([this](const fpe::Progress& p) { emit progressed(p); },
                                                 [this](const fpe::LogEvent& e) { emit logged(static_cast<int>(e.level), uiText(e.text)); });
        m_result = std::make_shared<fpe::RunResult>(std::move(result));
    } catch (const fpe::EvalError& e) {
        // 시작하지 못한 평가 (폴더, 실행 호스트, DLL 로드 실패): 화면에 알릴 메시지로 남긴다
        m_error = uiText(e.what());
    } catch (const std::exception& e) {  // 예상하지 못한 예외도 스레드 밖으로 새지 않게
        m_error = uiText(e.what());
    }
}

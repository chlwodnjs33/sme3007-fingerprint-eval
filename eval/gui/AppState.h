// GUI 전체가 함께 쓰는 상태: 입력(알고리즘, DB, 규칙, 실행 설정)과 마지막 평가 결과.
//
// 화면(페이지)끼리는 서로 직접 부르지 않는다. 모두 AppState의 함수로 값을 바꾸고, AppState가 보내는
// 시그널(setupChanged, planChanged ...)을 받아 자기 화면을 새로 그린다.
//
// [캡슐화] 값은 모두 private 멤버이고, 읽기는 const 접근 함수, 바꾸기는 set 함수로만 한다.
// set 함수가 값 검사, 계획 다시 만들기, 시그널 보내기를 함께 처리하므로 화면이 이를 잊어버릴 수 없다.
#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <memory>

#include "QtConvert.h"
#include "eval/Database.h"
#include "eval/Plan.h"
#include "eval/RunResult.h"

class DatabaseLoader;

class AppState : public QObject {
    Q_OBJECT
public:
    // 알고리즘 DLL 검사 결과
    struct DllStatus {
        QString path;
        int bits = 0;
        bool ok = false;
        QString message;  // 화면에 보여 줄 검사 결과
    };
    // 저장 폴더들 (리포트 폴더가 비어 있으면 <평가 결과 폴더>/report)
    struct Folders {
        QString templates, output, reports;
    };
    // 부분 평가 (실행 순서로 first..last번째 비교만, 1부터)
    struct Partial {
        bool enabled = false;
        size_t first = 1, last = 0;  // last = 0 이면 끝까지
    };
    struct RunSettings {
        int workers = 4;
        int extractTimeoutMs = 15000, compareTimeoutMs = 5000;
        fpe::ScorePolicy scorePolicy = fpe::ScorePolicy::RejectExtraDecimals;
        bool saveTemplates = true;
    };
    // 마지막 평가 결과와 그 평가에 쓴 DB·계획
    struct Result {
        std::shared_ptr<const fpe::Database> db;
        std::shared_ptr<const fpe::Plan> plan;
        std::shared_ptr<fpe::RunResult> run;
        bool valid() const { return db && plan && run; }
    };

    explicit AppState(QObject* parent = nullptr);
    ~AppState() override;  // 아직 DB를 읽고 있는 스레드가 있으면 끝날 때까지 기다린다

    // ---- 1. 시험 설정
    const DllStatus& dll() const { return m_dll; }
    void setDll(const QString& path);
    const QString& databasePath() const { return m_databasePath; }
    fpe::NamingScheme namingScheme() const { return m_namingScheme; }
    std::shared_ptr<const fpe::Database> database() const { return m_database; }  // 아직 없으면 nullptr
    const QString& databaseInfo() const { return m_databaseInfo; }
    void setDatabase(const QString& path, fpe::NamingScheme scheme);  // 백그라운드에서 읽고, 끝나면 setupChanged
    bool isDatabaseLoading() const { return m_loader != nullptr; }
    int iType() const { return m_iType; }
    void setIType(int iType);
    const Folders& folders() const { return m_folders; }
    void setFolders(const Folders& folders) { m_folders = folders; }

    // ---- 2. 시험 규칙과 계획
    const fpe::PlanRules& rules() const { return m_rules; }
    void setRules(const fpe::PlanRules& rules);  // 규칙으로 계획을 다시 만든다
    void useRulePlan();                          // 파일 계획 대신 규칙 계획으로 되돌린다
    void loadPlanFile(const QString& file);      // 저장한 계획/비교쌍 파일. 실패하면 fpe::EvalError
    const QString& planFile() const { return m_planFile; }  // 파일에서 불러온 계획이면 그 경로
    std::shared_ptr<const fpe::Plan> fullPlan() const { return m_fullPlan; }  // 규칙/파일로 만든 전체 계획
    std::shared_ptr<const fpe::Plan> plan() const { return m_plan; }          // 실제로 실행할 계획 (부분 평가 적용)
    const Partial& partial() const { return m_partial; }
    void setPartial(const Partial& partial);

    // ---- 3. 실행
    const RunSettings& runSettings() const { return m_runSettings; }
    void setRunSettings(const RunSettings& settings) { m_runSettings = settings; }
    fpe::RunConfig makeRunConfig() const;
    bool readyToRun(QString* why) const;
    bool isRunning() const { return m_running; }
    void setRunning(bool running);

    // ---- 4. 결과
    const Result& result() const { return m_result; }
    void setResult(const Result& result);
    void loadRunFolder(const QString& dir);  // 지난 평가 불러오기. 실패하면 fpe::EvalError
    const fpe::MetricOptions& metricOptions() const { return m_metricOptions; }
    void setMetricOptions(const fpe::MetricOptions& options);  // 지표를 다시 계산한다
    const fpe::Metrics& metrics() const { return m_metrics; }

    // ---- 5. 리포트 (마지막으로 만든 파일 목록. 새 결과가 들어오면 비운다)
    const QStringList& reportFiles() const { return m_reportFiles; }
    void setReportFiles(const QStringList& files);

    // ---- 설정 저장 (다음 실행 때 마지막 경로를 기억)
    void loadSettings();
    void saveSettings() const;

signals:
    void setupChanged();
    void planChanged();
    void resultChanged();
    void metricsChanged();
    void runningChanged(bool running);
    void reportChanged();

private:
    void applyPartial();  // m_fullPlan 에 부분 평가를 적용해 m_plan 을 만든다
    void guessIType(const fpe::Database& db);
    void onDatabaseLoaded(DatabaseLoader* loader);

    DllStatus m_dll;
    QString m_databasePath;
    fpe::NamingScheme m_namingScheme = fpe::NamingScheme::Auto;
    std::shared_ptr<fpe::Database> m_database;
    QString m_databaseInfo;
    DatabaseLoader* m_loader = nullptr;  // 지금 읽고 있는 DB (없으면 nullptr)
    int m_iType = 1;
    bool m_iTypeChosen = false;  // DB를 읽는 동안 iType을 직접 골랐으면 영상 크기로 짐작하지 않는다
    Folders m_folders;

    fpe::PlanRules m_rules;
    QString m_planFile;
    std::shared_ptr<const fpe::Plan> m_fullPlan, m_plan;
    Partial m_partial;

    RunSettings m_runSettings;
    bool m_running = false;

    Result m_result;
    fpe::MetricOptions m_metricOptions;
    fpe::Metrics m_metrics;
    QStringList m_reportFiles;
};

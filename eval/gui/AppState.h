// Shared state of the GUI: inputs (algorithm, database, rules), the last evaluation and its metrics.
// Pages read/modify it and react to its signals; no page talks to another page directly.
#pragma once
#include <QObject>
#include <QString>
#include <memory>

#include "eval/plan.h"
#include "eval/report.h"
#include "eval/runner.h"

class AppState : public QObject {
    Q_OBJECT
public:
    explicit AppState(QObject* parent = nullptr);

    // ---- setup
    QString dllPath;
    int dllBits = 0;
    bool dllOk = false;
    QString dllInfo;  // human-readable validation result

    QString dbPath;
    fpe::NamingScheme scheme = fpe::NamingScheme::Auto;
    std::shared_ptr<fpe::Database> db;  // null until a folder was scanned successfully
    QString dbInfo;
    int iType = 1;

    QString templateDir, outputDir, reportDir;  // reportDir empty = <run>/report

    // ---- plan
    fpe::PlanRules rules;
    std::shared_ptr<fpe::Plan> basePlan;  // generated or loaded
    std::shared_ptr<fpe::Plan> plan;      // what will run: basePlan, or a slice of it (partial evaluation)
    QString planFile;  // non-empty when the plan was loaded from a file (reproduction / partial evaluation)
    bool partial = false;
    size_t partialFirst = 1, partialLast = 0;  // 1-based, inclusive, execution order
    size_t duplicateImages = 0;               // images whose content equals an earlier image

    // ---- run settings
    int workers = 4;
    int extractTimeoutMs = 15000, compareTimeoutMs = 5000;
    fpe::ScorePolicy scorePolicy = fpe::ScorePolicy::RejectExtraDecimals;
    bool saveTemplates = true;

    // ---- last evaluation (copies of the inputs it ran with)
    std::shared_ptr<const fpe::Database> resultDb;
    std::shared_ptr<const fpe::Plan> resultPlan;
    std::shared_ptr<fpe::RunResult> result;
    fpe::MetricOptions metricOptions;
    fpe::Metrics metrics;
    bool running = false;

    fpe::RunConfig makeRunConfig() const;
    bool readyToRun(QString* why) const;

    void setDll(const QString& path);
    void setDatabase(const QString& path, fpe::NamingScheme scheme);
    void setIType(int t);
    void regeneratePlan();                 // from rules (clears planFile)
    bool loadPlanFile(const QString& file, QString* error);
    void setPartial(bool on, size_t first, size_t last);
    bool loadRunFolder(const QString& dir, QString* error);  // previous evaluation -> result
    void setResult(std::shared_ptr<fpe::RunResult> r, std::shared_ptr<const fpe::Database> db,
                   std::shared_ptr<const fpe::Plan> plan);
    void setMetricOptions(const fpe::MetricOptions& o);
    void setRunning(bool r);

    void loadSettings();
    void saveSettings() const;

signals:
    void setupChanged();
    void planChanged();
    void resultChanged();
    void metricsChanged();
    void runningChanged(bool running);
};

// UTF-8 bridges between the core (std::string) and Qt (QString)
inline QString qs(const std::string& s) { return QString::fromUtf8(s.data(), static_cast<int>(s.size())); }
inline std::string us(const QString& s) { return s.toUtf8().toStdString(); }
inline fpe::fs::path qpath(const QString& s) { return fpe::toPath(us(s)); }
inline QString pathq(const fpe::fs::path& p) { return qs(fpe::toUtf8(p)); }

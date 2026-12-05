#include "AppState.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>
#include <algorithm>
#include <thread>

#include "DatabaseLoader.h"
#include "eval/AlgoWorker.h"
#include "eval/DllFile.h"
#include "eval/Errors.h"
#include "eval/Image.h"
#include "eval/PlanFile.h"
#include "eval/PlanGenerator.h"
#include "eval/RunFolder.h"
#include "eval/Sha256.h"

AppState::AppState(QObject* parent) : QObject(parent) {
    m_runSettings.workers = static_cast<int>(std::max(1u, std::min(16u, std::thread::hardware_concurrency())));
    m_rules = fpe::PlanRules::preset(fpe::PlanRules::Preset::FvcProtocol);
}

AppState::~AppState() {
    // 실행 중인 QThread 객체를 지우면 프로그램이 끝나 버리므로, 남은 DB 읽기 스레드를 기다린다
    for (DatabaseLoader* loader : findChildren<DatabaseLoader*>()) loader->wait();
}

// ================================================================== 1. 시험 설정
void AppState::setDll(const QString& path) {
    m_dll = DllStatus{};
    m_dll.path = path;
    if (!path.isEmpty()) {
        try {
            const fpe::DllFile dll(qpath(path));
            m_dll.bits = dll.pointerBits();
            QStringList missing;
            for (const std::string& f : dll.missingKisaFunctions()) missing << qs(f);
            QString hostProblem;
            try {
                fpe::AlgoWorker::findHostExecutable(m_dll.bits);
            } catch (const fpe::AlgorithmError& e) {
                hostProblem = uiText(e.what());
            }
            if (!missing.isEmpty()) {
                m_dll.message = tr("%1-bit DLL, 필수 함수 없음: %2").arg(m_dll.bits).arg(missing.join(", "));
            } else if (!hostProblem.isEmpty()) {
                m_dll.message = tr("%1-bit DLL, 실행 호스트 없음: %2").arg(m_dll.bits).arg(hostProblem);
            } else {
                m_dll.ok = true;
                m_dll.message = tr("%1-bit DLL · KISA_Enroll / KISA_Attempt / KISA_Compare 확인 · SHA-256 %2…")
                                    .arg(m_dll.bits)
                                    .arg(qs(fpe::Sha256::ofFile(qpath(path))).left(16));
            }
        } catch (const fpe::AlgorithmError& e) {  // PE 파일이 아님
            m_dll.message = tr("사용할 수 없는 파일: %1").arg(uiText(e.what()));
        }
    }
    emit setupChanged();
}

void AppState::setDatabase(const QString& path, fpe::NamingScheme scheme) {
    m_databasePath = path;
    m_namingScheme = scheme;
    m_database.reset();
    m_databaseInfo.clear();
    m_iTypeChosen = false;
    if (m_loader) {
        m_loader->disconnect(this);  // 앞서 고른 폴더의 결과는 버린다 (그 스레드는 끝나면 스스로 지워진다)
        m_loader = nullptr;
    }
    if (!path.isEmpty()) {
        m_loader = new DatabaseLoader(path, scheme, this);
        DatabaseLoader* loader = m_loader;
        connect(loader, &QThread::finished, this, [this, loader] { onDatabaseLoaded(loader); });
        connect(loader, &QThread::finished, loader, &QObject::deleteLater);
        m_databaseInfo = tr("영상을 읽는 중입니다…");
        loader->start();
    }
    emit setupChanged();
    useRulePlan();
}

void AppState::onDatabaseLoaded(DatabaseLoader* loader) {
    if (loader != m_loader) return;  // 그사이 다른 폴더를 골랐다
    m_loader = nullptr;
    if (const std::shared_ptr<fpe::Database> db = loader->database()) {
        m_databaseInfo = uiText(db->summary()) + tr(" · 파일명 규칙: ") + uiText(db->schemeName());
        if (loader->duplicates()) m_databaseInfo += tr(" · 내용이 같은 영상 %1장 (서로 비교하지 않음)").arg(loader->duplicates());
        if (!m_iTypeChosen) guessIType(*db);
        m_database = db;
    } else {
        m_databaseInfo = uiText(loader->error());
    }
    emit setupChanged();
    useRulePlan();
}

// 첫 영상의 크기로 센서(iType)를 짐작한다
void AppState::guessIType(const fpe::Database& db) {
    const fpe::Sample& first = db.samples().front();
    if (fpe::toLower(fpe::toUtf8(first.path.extension())) == ".raw") {
        std::error_code ec;
        const auto size = fpe::fs::file_size(first.path, ec);
        for (const fpe::SensorProfile& sensor : fpe::SensorProfile::all())
            if (!ec && size == static_cast<uintmax_t>(sensor.width) * sensor.height) m_iType = sensor.iType;
        return;
    }
    try {
        const fpe::GrayImage image = fpe::loadImage(first.path);
        if (const fpe::SensorProfile* sensor = fpe::SensorProfile::findBySize(image.width, image.height)) m_iType = sensor->iType;
    } catch (const fpe::ImageError&) {
        // 읽을 수 없으면 짐작하지 않는다 (사전 점검에서 알려 준다)
    }
}

void AppState::setIType(int iType) {
    m_iType = iType;
    m_iTypeChosen = true;
    emit setupChanged();
}

// ================================================================== 2. 시험 규칙과 계획
void AppState::setRules(const fpe::PlanRules& rules) {
    m_rules = rules;
    useRulePlan();
}

void AppState::useRulePlan() {
    m_planFile.clear();
    if (m_database) m_fullPlan = std::make_shared<const fpe::Plan>(fpe::PlanGenerator(*m_database, m_rules).generate());
    else m_fullPlan.reset();
    applyPartial();
    emit planChanged();
}

void AppState::loadPlanFile(const QString& file) {
    if (!m_database) throw fpe::EvalError(us(tr("먼저 테스트 DB를 선택하세요.")));
    // 비교쌍 목록(seed 줄 없음)은 규칙 화면의 seed로 순서를 섞는다. 저장한 계획은 그대로 재현한다.
    m_fullPlan = std::make_shared<const fpe::Plan>(fpe::PlanFile::load(*m_database, qpath(file), false, m_rules.seed));  // 실패하면 예외
    m_planFile = file;
    applyPartial();
    emit planChanged();
}

void AppState::setPartial(const Partial& partial) {
    m_partial = partial;
    applyPartial();
    emit planChanged();
}

void AppState::applyPartial() {
    if (!m_fullPlan || !m_database || !m_partial.enabled) {
        m_plan = m_fullPlan;
        return;
    }
    const size_t last = m_partial.last ? m_partial.last : m_fullPlan->comparisons.size();
    m_plan = std::make_shared<const fpe::Plan>(m_fullPlan->slice(m_partial.first, last, m_database->samples().size()));
}

// ================================================================== 3. 실행
fpe::RunConfig AppState::makeRunConfig() const {
    fpe::RunConfig c;
    c.dll = qpath(m_dll.path);
    c.iType = m_iType;
    if (const fpe::SensorProfile* sensor = fpe::SensorProfile::find(m_iType)) c.imageWidth = sensor->width, c.imageHeight = sensor->height;
    c.workers = m_runSettings.workers;
    c.extractTimeoutMs = m_runSettings.extractTimeoutMs;
    c.compareTimeoutMs = m_runSettings.compareTimeoutMs;
    c.scorePolicy = m_runSettings.scorePolicy;
    c.metricOptions = m_metricOptions;
    c.outputDir = qpath(m_folders.output);
    c.templateDir = qpath(m_folders.templates);
    c.saveTemplates = m_runSettings.saveTemplates;
    return c;
}

bool AppState::readyToRun(QString* why) const {
    auto notReady = [&](const QString& reason) {
        if (why) *why = reason;
        return false;
    };
    if (!m_dll.ok) return notReady(tr("1단계에서 평가할 알고리즘 DLL을 선택하세요."));
    if (isDatabaseLoading()) return notReady(tr("테스트 DB의 영상을 읽는 중입니다…"));
    if (!m_database) return notReady(tr("1단계에서 테스트 DB 폴더를 선택하세요."));
    if (!m_plan || m_plan->comparisons.empty()) return notReady(tr("시험 계획에 비교가 없습니다. 2단계에서 규칙을 확인하세요."));
    if (m_folders.output.isEmpty()) return notReady(tr("1단계에서 평가 로그 저장 폴더를 선택하세요."));
    return true;
}

void AppState::setRunning(bool running) {
    m_running = running;
    emit runningChanged(running);
}

// ================================================================== 4. 결과
void AppState::setResult(const Result& result) {
    m_result = result;
    m_reportFiles.clear();  // 새 결과에는 아직 리포트가 없다
    if (m_result.valid()) m_metrics = m_result.run->metrics(*m_result.plan);
    emit resultChanged();
    emit metricsChanged();
    emit reportChanged();
}

void AppState::setReportFiles(const QStringList& files) {
    m_reportFiles = files;
    emit reportChanged();
}

void AppState::loadRunFolder(const QString& dir) {
    const fpe::LoadedRun loaded = fpe::RunFolder::load(qpath(dir));  // 실패하면 예외가 화면까지 전달된다
    m_metricOptions = loaded.result->config.metricOptions;
    setResult({loaded.db, loaded.plan, loaded.result});
}

void AppState::setMetricOptions(const fpe::MetricOptions& options) {
    m_metricOptions = options;
    if (!m_result.valid()) return;
    m_result.run->config.metricOptions = options;  // 리포트의 "적용 수식"에도 반영
    m_metrics = m_result.run->metrics(*m_result.plan);
    emit metricsChanged();
}

// ================================================================== 설정 저장
void AppState::loadSettings() {
    QSettings s;
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/FpEval";
    m_folders.output = s.value("outputDir", documents + "/results").toString();
    m_folders.templates = s.value("templateDir", documents + "/templates").toString();
    m_folders.reports = s.value("reportDir").toString();
    m_runSettings.workers = s.value("workers", m_runSettings.workers).toInt();
    m_runSettings.extractTimeoutMs = s.value("extractTimeoutMs", m_runSettings.extractTimeoutMs).toInt();
    m_runSettings.compareTimeoutMs = s.value("compareTimeoutMs", m_runSettings.compareTimeoutMs).toInt();
    m_runSettings.scorePolicy = static_cast<fpe::ScorePolicy>(s.value("scorePolicy", static_cast<int>(m_runSettings.scorePolicy)).toInt());
    // 처음 실행이면 설치 폴더의 algorithm\FpAlgo.dll (우리 알고리즘)을 미리 골라 둔다
    const QString bundledDll = QDir::toNativeSeparators(QCoreApplication::applicationDirPath() + "/algorithm/FpAlgo.dll");
    const QString dll = s.value("dllPath", bundledDll).toString();
    const QString database = s.value("dbPath").toString();
    if (!dll.isEmpty() && QFile::exists(dll)) setDll(dll);
    if (!database.isEmpty() && QDir(database).exists())
        setDatabase(database, static_cast<fpe::NamingScheme>(s.value("scheme", 0).toInt()));
    if (s.contains("iType")) setIType(s.value("iType").toInt());
}

void AppState::saveSettings() const {
    QSettings s;
    s.setValue("outputDir", m_folders.output);
    s.setValue("templateDir", m_folders.templates);
    s.setValue("reportDir", m_folders.reports);
    s.setValue("workers", m_runSettings.workers);
    s.setValue("extractTimeoutMs", m_runSettings.extractTimeoutMs);
    s.setValue("compareTimeoutMs", m_runSettings.compareTimeoutMs);
    s.setValue("scorePolicy", static_cast<int>(m_runSettings.scorePolicy));
    s.setValue("dllPath", m_dll.path);
    s.setValue("dbPath", m_databasePath);
    s.setValue("scheme", static_cast<int>(m_namingScheme));
    s.setValue("iType", m_iType);
}
